// own
#include <platform/ActivityGuard.hpp>

ActivityGuard::ActivityGuard(const char *)
    : token_(nullptr)
{
}

ActivityGuard::~ActivityGuard() = default;
