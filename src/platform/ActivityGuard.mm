// own
#include <platform/ActivityGuard.hpp>

// apple
#import <Foundation/Foundation.h>

ActivityGuard::ActivityGuard(const char *reason)
    : token_(nullptr)
{
    NSActivityOptions options = NSActivityUserInitiatedAllowingIdleSystemSleep | NSActivityLatencyCritical;
    id activity = [[NSProcessInfo processInfo] beginActivityWithOptions:options reason:[NSString stringWithUTF8String:reason]];

    token_ = (__bridge_retained void *)activity;
}

ActivityGuard::~ActivityGuard()
{
    if (token_ == nullptr)
        return;

    id activity = (__bridge_transfer id)token_;

    [[NSProcessInfo processInfo] endActivity:activity];
}
