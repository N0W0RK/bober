#include "lld.h"

#include "lld/Common/Driver.h"
#include "llvm/ADT/EquivalenceClasses.h"
#include "llvm/ADT/MapVector.h"
#include "llvm/ADT/PostOrderIterator.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/DIBuilder.h"
#include "llvm/IR/DebugInfoMetadata.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/Module.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/Transforms/Utils/Cloning.h"
#include "llvm/Transforms/Utils/ModuleUtils.h"
#include "llvm/Support/raw_ostream.h"
#include <vector>

LLD_HAS_DRIVER(elf)
LLD_HAS_DRIVER(macho)

// The mains of lldb, lldb-server and lldb-dap, renamed in their libraries (lldb.patch).
int lldb_driver_main(int argc, const char *argv[]);
int lldb_server_main(int argc, char *argv[]);
int lldb_dap_main(int argc, char *argv[]);

int bober_lld(int n, const char **args) {
	std::vector<const char *> argv(args, args + n);
	return lld::lldMain(argv, llvm::outs(), llvm::errs(), {{lld::Gnu, &lld::elf::link}, {lld::Darwin, &lld::macho::link}})
		.retCode;
}

int bober_lldb(int n, const char **args) { return lldb_driver_main(n, args); }

int bober_lldb_server(int n, const char **args) {
#ifdef __APPLE__
	return 1;
#else
	return lldb_server_main(n, const_cast<char **>(args));
#endif
}

int bober_lldb_dap(int n, const char **args) { return lldb_dap_main(n, const_cast<char **>(args)); }

LLVMTargetMachineRef bober_target_machine(LLVMTargetRef t, const char *triple, const char *cpu,
	LLVMCodeGenOptLevel level) {
	llvm::TargetOptions o;
	o.MCOptions.MachORelocatableDwarf = true;
	o.MCOptions.LibraryOptions = &llvm::cl::getCAPILibraryOptions(); // -mllvm's
	auto *target = reinterpret_cast<llvm::Target *>(t); // as TargetMachineC.cpp unwraps one
	return reinterpret_cast<LLVMTargetMachineRef>(target->createTargetMachine(llvm::Triple(triple), cpu, "", o,
		llvm::Reloc::PIC_, std::nullopt, static_cast<llvm::CodeGenOptLevel>(level)));
}

void bober_first(LLVMValueRef f) {
	auto *fn = llvm::unwrap<llvm::Function>(f);
	auto &fs = fn->getParent()->getFunctionList();
	fs.splice(fs.begin(), fs, fn->getIterator());
}

void bober_relocated(LLVMModuleRef m) {
	using namespace llvm;
	for (Function &f : *unwrap(m)) {
		if (!f.getSubprogram() || !f.hasGC()) {
			continue;
		}
		// The values of one object: a gc.relocate's and the value it relocates, a phi's and its incoming values if those
		// but its own are of one.
		EquivalenceClasses<Value *> same;
		for (bool changed = true; changed;) {
			changed = false;
			for (Instruction &i : instructions(f)) {
				Value *of = nullptr;
				if (auto *moved = dyn_cast<GCRelocateInst>(&i)) {
					of = moved->getDerivedPtr();
				} else if (auto *phi = dyn_cast<PHINode>(&i)) {
					for (Value *x : phi->incoming_values()) {
						if (same.isEquivalent(x, phi)) {
							continue;
						} else if (of != nullptr && !same.isEquivalent(of, x)) {
							of = nullptr;
							break;
						}
						of = x;
					}
				}
				if (of != nullptr && !same.isEquivalent(of, &i)) {
					same.unionSets(of, &i);
					changed = true;
				}
			}
		}
		auto object = [&](Value *v) { return same.getOrInsertLeaderValue(v); };
		// Of each variable, the object it holds at the end of each block, as its #dbg_values say and its predecessors
		// agree on, in the order they were set, which the records made follow; and a record of it to copy.
		using Vars = MapVector<DebugVariable, Value *>;
		DenseMap<BasicBlock *, Vars> out;
		DenseMap<DebugVariable, DbgVariableRecord *> records;
		auto copy = [&](Value *v, const DebugVariable &k) {
			DbgVariableRecord *r = records[k];
			return DbgVariableRecord::createDbgVariableRecord(v, r->getVariable(), r->getExpression(),
				r->getDebugLoc().get());
		};
		// The variables at the end of b; if emit, each phi of b and gc.relocate in it made to hold those of its object.
		auto walk = [&](BasicBlock *b, bool emit) {
			Vars vars;
			bool first = true;
			for (BasicBlock *p : predecessors(b)) {
				auto at = out.find(p);
				if (at == out.end()) {
					continue;
				} else if (first) {
					vars = at->second;
					first = false;
				} else {
					vars.remove_if([&](auto &e) { return at->second.lookup(e.first) != e.second; });
				}
			}
			for (PHINode &phi : b->phis()) {
				for (auto [k, v] : vars) {
					if (emit && object(&phi) == v) {
						b->insertDbgRecordBefore(copy(&phi, k), b->getFirstInsertionPt());
					}
				}
			}
			for (Instruction &i : *b) {
				for (DbgVariableRecord &r : filterDbgVars(i.getDbgRecordRange())) {
					if (r.isDbgValue() && !r.hasArgList()) {
						vars[DebugVariable(&r)] = object(r.getVariableLocationOp(0));
						records[DebugVariable(&r)] = &r;
					} else {
						vars.erase(DebugVariable(&r));
					}
				}
				if (emit && isa<GCRelocateInst>(i)) {
					for (auto [k, v] : vars) {
						if (object(&i) == v) {
							b->insertDbgRecordAfter(copy(&i, k), &i);
						}
					}
				}
			}
			return vars;
		};
		ReversePostOrderTraversal<Function *> order(&f);
		for (bool changed = true; changed;) {
			changed = false;
			for (BasicBlock *b : order) {
				Vars vars = walk(b, false);
				changed |= !out.contains(b) || !equal(vars, out[b]);
				out[b] = std::move(vars);
			}
		}
		for (BasicBlock *b : order) {
			walk(b, true);
		}
	}
}

namespace {
/// Declares in a part each global of the module it is cut of that what the part defines uses.
struct Declarer : llvm::ValueMaterializer {
	llvm::Module &part;
	explicit Declarer(llvm::Module &part) : part(part) {}
	llvm::Value *materialize(llvm::Value *v) override {
		auto *g = llvm::dyn_cast<llvm::GlobalValue>(v);
		if (g == nullptr) {
			return nullptr;
		}
		if (!g->getValueType()->isFunctionTy()) {
			return new llvm::GlobalVariable(part, g->getValueType(), false, llvm::GlobalValue::ExternalLinkage, nullptr,
				g->getName(), nullptr, g->getThreadLocalMode(), g->getAddressSpace());
		}
		auto *f = llvm::Function::Create(llvm::cast<llvm::FunctionType>(g->getValueType()),
			llvm::GlobalValue::ExternalLinkage, g->getAddressSpace(), g->getName(), &part);
		if (auto *from = llvm::dyn_cast<llvm::Function>(g)) {
			f->setAttributes(from->getAttributes());
			f->setCallingConv(from->getCallingConv());
		}
		return f;
	}
};
} // namespace

LLVMModuleRef bober_part(LLVMModuleRef m, LLVMValueRef *defs, size_t n) {
	using namespace llvm;
	Module &from = *unwrap(m);
	auto part = std::make_unique<Module>(from.getModuleIdentifier(), from.getContext());
	part->setSourceFileName(from.getSourceFileName());
	part->setDataLayout(from.getDataLayout());
	part->setTargetTriple(from.getTargetTriple());
	ValueToValueMapTy map;
	Declarer declare(*part);
	std::vector<GlobalValue *> own;
	for (size_t i = 0; i < n; i++) {
		auto *g = unwrap<GlobalValue>(defs[i]);
		GlobalValue *d;
		if (auto *f = dyn_cast<Function>(g)) {
			auto *to = Function::Create(f->getFunctionType(), f->getLinkage(), f->getAddressSpace(), f->getName(),
				part.get());
			to->copyAttributesFrom(f);
			to->setPersonalityFn(nullptr); // the module's, mapped below
			d = to;
		} else if (auto *v = dyn_cast<GlobalVariable>(g)) {
			auto *to = new GlobalVariable(*part, v->getValueType(), v->isConstant(), v->getLinkage(), nullptr,
				v->getName(), nullptr, v->getThreadLocalMode(), v->getAddressSpace());
			to->copyAttributesFrom(v);
			d = to;
		} else {
			auto *to = GlobalAlias::create(g->getValueType(), g->getAddressSpace(), g->getLinkage(), g->getName(),
				part.get());
			to->copyAttributesFrom(cast<GlobalAlias>(g));
			d = to;
		}
		map[g] = d;
		own.push_back(g);
	}
	auto mapped = [&](const Constant *c) { return MapValue(c, map, RF_None, nullptr, &declare); };
	for (GlobalValue *g : own) {
		if (auto *f = dyn_cast<Function>(g)) {
			auto *to = cast<Function>(map[g]);
			auto arg = to->arg_begin();
			for (const Argument &a : f->args()) {
				arg->setName(a.getName());
				map[&a] = &*arg++;
			}
			SmallVector<ReturnInst *, 8> returns;
			CloneFunctionInto(to, f, map, CloneFunctionChangeType::ClonedModule, returns, "", nullptr, nullptr, &declare);
			if (f->hasPersonalityFn()) {
				to->setPersonalityFn(mapped(f->getPersonalityFn()));
			}
		} else if (auto *v = dyn_cast<GlobalVariable>(g)) {
			cast<GlobalVariable>(map[g])->setInitializer(mapped(v->getInitializer()));
		} else {
			cast<GlobalAlias>(map[g])->setAliasee(mapped(cast<GlobalAlias>(g)->getAliasee()));
		}
	}
	for (const NamedMDNode &md : from.named_metadata()) {
		NamedMDNode *to = part->getOrInsertNamedMetadata(md.getName());
		for (const MDNode *x : md.operands()) {
			to->addOperand(MapMetadata(x, map, RF_None, nullptr, &declare));
		}
	}
	SmallVector<GlobalValue *> used;
	collectUsedGlobalVariables(from, used, true);
	SmallVector<GlobalValue *> kept;
	for (GlobalValue *g : used) {
		if (auto it = map.find(g); it != map.end() && !cast<GlobalValue>(it->second)->isDeclaration()) {
			kept.push_back(cast<GlobalValue>(it->second));
		}
	}
	appendToCompilerUsed(*part, kept);
	return wrap(part.release());
}

LLVMMetadataRef bober_compile_unit(LLVMDIBuilderRef di, LLVMMetadataRef file, const char *producer, size_t n) {
	using namespace llvm;
	auto *b = reinterpret_cast<DIBuilder *>(di); // as DebugInfo.cpp unwraps one
	return wrap(b->createCompileUnit(0xb0b0, unwrap<DIFile>(file), StringRef(producer, n), false, "", 0));
}

LLVMMetadataRef bober_reference(LLVMDIBuilderRef di, LLVMMetadataRef to) {
	using namespace llvm;
	auto *b = reinterpret_cast<DIBuilder *>(di);
	return wrap(b->createReferenceType(dwarf::DW_TAG_reference_type, unwrap<DIType>(to), 64));
}
