// own
#include <TsgExtension.hpp>
#include <Version.hpp>

// zmq
#include <zmq.h>

// std
#include <string>

using namespace godot;

String TsgExtension::libzmqVersion()
{
    int major = 0;
    int minor = 0;
    int patch = 0;
    zmq_version(&major, &minor, &patch);

    return String(std::to_string(major).c_str()) + "." + String(std::to_string(minor).c_str()) + "." + String(std::to_string(patch).c_str());
}

String TsgExtension::version()
{
    return PROJECT_VERSION;
}

void TsgExtension::_bind_methods()
{
    ClassDB::bind_static_method("TsgExtension", D_METHOD("get_libzmq_version"), &TsgExtension::libzmqVersion);
    ClassDB::bind_static_method("TsgExtension", D_METHOD("get_version"), &TsgExtension::version);
}
