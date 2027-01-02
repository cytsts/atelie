// SPDX-License-Identifier: MIT
#include <dlfcn.h>
#include <sys/mman.h>
#include <unistd.h>

#include <algorithm>

#include "load_library.h"

namespace atelie {
void* load_library(const std::string& name, const std::string& bytes, std::string& why) {
    const int copy = memfd_create(name.c_str(), MFD_CLOEXEC);
    size_t done = 0;
    for (ssize_t n = 1; copy >= 0 && n > 0 && done < bytes.size(); done += size_t(std::max<ssize_t>(n, 0))) n = write(copy, bytes.data() + done, bytes.size() - done);
    void* library = copy >= 0 && done == bytes.size() ? dlopen(("/proc/self/fd/" + std::to_string(copy)).c_str(), RTLD_NOW | RTLD_LOCAL) : nullptr;
    const char* failed = library ? nullptr : dlerror();
    if (!library && copy >= 0) ::close(copy);
    if (!library) why = failed ? failed : "não há memória";
    return library;
}
}  // namespace atelie
