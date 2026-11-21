#ifndef TSGEXTENSION_HPP
#define TSGEXTENSION_HPP

// godot
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string.hpp>

/**
 * Información de la extensión, accesible desde GDScript mediante métodos
 * estáticos (`TsgExtension.get_version()`).
 */
class TsgExtension : public godot::Object
{
    GDCLASS(TsgExtension, godot::Object)

public:
    /**
     * Versión de libzmq con la que se compiló la extensión, p. ej. "4.3.5".
     */
    static godot::String libzmqVersion();

    /**
     * Versión de la extensión (la de `project()` en CMakeLists.txt), p. ej. "0.9.0".
     */
    static godot::String version();

protected:
    static void _bind_methods();
};

#endif
