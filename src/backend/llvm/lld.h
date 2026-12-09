// LLD's ELF and Mach-O linkers as a C function, for bober code to link in its own process, lldb's command line and its
// server, and LLVM's C++ API that its C API lacks.
#pragma once

#include "llvm-c/TargetMachine.h"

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

/// The target machine of t for triple and cpu as LLVMCreateTargetMachine makes it, of position-independent code at
/// level, but whose DWARF in Mach-O has relocations between its sections, as in ELF, that bober's linker links:
/// without, each object's is a unit of its own, as dsymutil takes it.
LLVMTargetMachineRef bober_target_machine(LLVMTargetRef t, const char *triple, const char *cpu,
	LLVMCodeGenOptLevel level);

/// Moves function f to the front of its module's functions.
void bober_first(LLVMValueRef f);

/// Has each value rewrite-statepoints-for-gc relocated in m's functions hold the variables the value it relocates held
/// where it relocates it, as it leaves them to that one, which is dead past the call that may collect.
void bober_relocated(LLVMModuleRef m);

/// A module, in m's context, of the n globals defs of m, each defined as there, of each other global of m they use a
/// declaration, and of llvm.compiler.used those of defs it lists.
LLVMModuleRef bober_part(LLVMModuleRef m, LLVMValueRef *defs, size_t n);

/// The compile unit of di's module, of the file and the n bytes of producer, in Bober, DW_LANG 0xb0b0 of the vendors'
/// range, which LLVM's C API takes no value outside its list of.
LLVMMetadataRef bober_compile_unit(LLVMDIBuilderRef di, LLVMMetadataRef file, const char *producer, size_t n);

/// A reference to to, of a pointer's 64 bits, which the C API leaves 0: LLVM then sizes a variable of it by to, and as no
/// store of a ref covers that, SROA leaves the variable no location.
LLVMMetadataRef bober_reference(LLVMDIBuilderRef di, LLVMMetadataRef to);

#ifdef __cplusplus
}
#endif
