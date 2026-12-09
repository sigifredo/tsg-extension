// own
#include <RegisterTypes.hpp>
#include <TsgExtension.hpp>
#include <stream/ZmqPublisher.hpp>
#include <stream/ZmqSubscriber.hpp>

// godot
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/godot.hpp>

using namespace godot;

void initializeTsgExtensionModule(ModuleInitializationLevel level)
{
    if (level != MODULE_INITIALIZATION_LEVEL_SCENE)
        return;

    ClassDB::register_class<TsgExtension>();
    ClassDB::register_class<ZmqPublisher>();
    ClassDB::register_class<ZmqSubscriber>();
}

void uninitializeTsgExtensionModule(ModuleInitializationLevel level)
{
    if (level != MODULE_INITIALIZATION_LEVEL_SCENE)
        return;
}

extern "C"
{
    GDExtensionBool GDE_EXPORT TsgExtensionInit(GDExtensionInterfaceGetProcAddress getProcAddress, const GDExtensionClassLibraryPtr library, GDExtensionInitialization *initialization)
    {
        GDExtensionBinding::InitObject initObject(getProcAddress, library, initialization);

        initObject.register_initializer(initializeTsgExtensionModule);
        initObject.register_terminator(uninitializeTsgExtensionModule);
        initObject.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);

        return initObject.init();
    }
}
