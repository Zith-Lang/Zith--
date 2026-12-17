#include "cli/options.hpp"
#ifdef ZITH_NATIVE_VM_DISPATCH
#include "vm/native-vm-dispatch-trampoline.hpp"
#endif

int main(const int argc, char **argv) {
#ifdef ZITH_NATIVE_VM_DISPATCH
    registerNativeVmDispatch();
#endif
    zith::Cli programm;
    programm.parseArgs(argc, argv);
    programm.loadFlags();
    programm.loadProject();
    return programm.dispatch();
}
