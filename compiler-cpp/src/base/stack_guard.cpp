// See stack_guard.h. Stacks grow downward on every target the port builds for.
#include "base/stack_guard.h"

#include "base/failure.h"

#include <cstddef>
#include <cstdint>
#include <sys/resource.h>

namespace azora {

namespace {

const char* stackBase = nullptr;
std::size_t stackLimit = 0;

}  // namespace

void initStackGuard() {
    char marker = 0;
    stackBase = &marker;
    std::size_t size = 8u << 20;  // the usual main-thread stack when the OS reports none
    struct rlimit limit {};
    if (getrlimit(RLIMIT_STACK, &limit) == 0 && limit.rlim_cur != RLIM_INFINITY && limit.rlim_cur > 0) {
        size = (std::size_t)limit.rlim_cur;
    }
    // Leave room for the frames between here and main, and for unwinding.
    const std::size_t margin = 512u << 10;
    stackLimit = size > 2 * margin ? size - margin : size / 2;
}

void checkStack() {
    if (!stackBase) return;
    char marker = 0;
    std::size_t used = (std::size_t)((std::uintptr_t)stackBase - (std::uintptr_t)&marker);
    if (used > stackLimit) failWith(FailureKind::StackOverflow, "");
}

}  // namespace azora
