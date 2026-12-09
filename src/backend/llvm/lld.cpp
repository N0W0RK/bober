#include "lld.h"

#include "lld/Common/Driver.h"
#include "llvm/IR/Module.h"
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

void bober_first(LLVMValueRef f) {
	auto *fn = llvm::unwrap<llvm::Function>(f);
	auto &fs = fn->getParent()->getFunctionList();
	fs.splice(fs.begin(), fs, fn->getIterator());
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
