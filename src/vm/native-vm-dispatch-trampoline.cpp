#include "vm/native-vm-dispatch-trampoline.hpp"

#include "vm/vm-v2.hpp"

extern "C" int32_t zith_native_vm_dispatch_entry(void *context, int32_t opcode);

void registerNativeVmDispatch() noexcept {
    zith::vm::installNativeDispatchRunner(&zith_native_vm_dispatch_entry);
}
