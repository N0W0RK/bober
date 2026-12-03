#include "lld.h"

#include "lld/Common/Driver.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/raw_ostream.h"
#include <vector>

LLD_HAS_DRIVER(elf)
LLD_HAS_DRIVER(macho)

// The mains of lldb and lldb-server, renamed in their libraries (lldb.patch).
int lldb_driver_main(int argc, const char *argv[]);
int lldb_server_main(int argc, char *argv[]);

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

void bober_first(LLVMValueRef f) {
	auto *fn = llvm::unwrap<llvm::Function>(f);
	auto &fs = fn->getParent()->getFunctionList();
	fs.splice(fs.begin(), fs, fn->getIterator());
}
