// LLD's ELF and Mach-O linkers as a C function, for bober code to link in its own process, lldb's command line and its
// server, and LLVM's C++ API that its C API lacks.
#pragma once

#include "llvm-c/Types.h"

#ifdef __cplusplus
extern "C" {
#endif

/// Links as the linker args[0] names, ld.lld or ld64.lld, does with the n arguments args; its errors go to stderr.
/// Returns the exit status that linker would.
int bober_lld(int n, const char **args);

/// Runs lldb's command line, as its main does with the n arguments args, args[0] its name; returns its exit status.
int bober_lldb(int n, const char **args);

/// Runs lldb-server, as its main does with the n arguments args, args[1] its mode, as gdbserver, which lldb runs on Linux;
/// returns its exit status. On macOS lldb runs Apple's debugserver instead, and this returns 1.
int bober_lldb_server(int n, const char **args);

/// Runs lldb-dap, as its main does with the n arguments args, args[0] its name: the Debug Adapter Protocol served on
/// stdin and stdout, by default; returns its exit status.
int bober_lldb_dap(int n, const char **args);

/// Moves function f to the front of its module's functions.
void bober_first(LLVMValueRef f);

/// A module, in m's context, of the n globals defs of m, each defined as there, of each other global of m they use a
/// declaration, and of llvm.compiler.used those of defs it lists.
LLVMModuleRef bober_part(LLVMModuleRef m, LLVMValueRef *defs, size_t n);

#ifdef __cplusplus
}
#endif
