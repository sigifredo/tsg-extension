# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Qué es

Extensión GDExtension para Godot 4.5 (C++23, godot-cpp como submódulo en la rama 4.5). Expone el nodo `ZmqSubscriber`, que recibe mensajes de un socket ZeroMQ SUB (libzmq, C-API) y los entrega a GDScript por señales, el nodo `ZmqPublisher`, que publica por un socket PUB lo que GDScript le entrega con `send()`, y la clase `TsgExtension`, con la versión de la extensión y de libzmq. El caso de uso del demo es transmitir video como JPEG por ZMQ PUB/SUB.

## Comandos

```bash
git submodule update --init          # godot-cpp (necesario la primera vez)
cmake -S . -B build/debug            # Debug por defecto -> godot-cpp template_debug
cmake --build build/debug -j 4   # nunca -j sin número: agota la RAM
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release   # template_release
cmake --build build/release -j 4
```

- Windows (generador de Visual Studio, multi-config): `-DCMAKE_BUILD_TYPE` se ignora y el tipo se elige con `cmake --build build/release --config Release -j 4`. Con CMake 4 el configure exige `"-DCMAKE_POLICY_VERSION_MINIMUM=3.5"` (libzmq declara un mínimo antiguo; en PowerShell va entre comillas o corta el `3.5`). La DLL queda en `build/<tipo>/bin/<Config>/`, no en `demo/bin/`; `.gdextension` no declara Windows.
- libzmq 4.3.5 se descarga (FetchContent, necesita red la primera vez) y se compila estática y mínima (sin libsodium, norm, pgm, gssapi ni libbsd); en Linux libstdc++/libgcc también se enlazan estáticas: el `.so` solo depende de libc y libm. No se instala `libzmq` del sistema.
- La biblioteca se escribe directamente en `demo/bin/` como `libtsg_extension.<plataforma>.<template>.<arch>.<so|dylib>` (Linux `.so`, macOS `.dylib`). Ese nombre debe coincidir con `demo/bin/tsg_extension.gdextension`; `GODOTCPP_SUFFIX` lo define godot-cpp. Los `.so` y `.dylib` están en `.gitignore`.
- `GODOTCPP_TARGET` se deriva del tipo de build; se puede forzar con `-DGODOTCPP_TARGET=editor`.
- No hay tests ni linter configurados.
- Probar el demo: abrir `demo/` en Godot 4.5 y ejecutar en paralelo el publicador de prueba (el endpoint por defecto de ambos lados es `tcp://127.0.0.1:5555`; el suscriptor hace `connect`, el publicador hace `bind`):

```bash
~/.python3-venv/bin/python tools/PublishJpeg.py --path tools/samples --fps 30   # --camera requiere opencv-python-headless
```

## Arquitectura

- `src/RegisterTypes.cpp`: punto de entrada `TsgExtensionInit` (debe coincidir con `entry_symbol` del `.gdextension`); registra las clases (`TsgExtension`, `ZmqPublisher`, `ZmqSubscriber`) en el nivel `SCENE`. Una clase nueva se registra aquí.
- `src/TsgExtension.cpp`: métodos estáticos `get_version()` (de `PROJECT_VERSION`) y `get_libzmq_version()` (de `zmq_version()`).
- `src/stream/ZmqPublisher.cpp`: mismo modelo de hilos que el suscriptor, al revés. `send(topic, payload)` copia el payload en el hilo principal y lo encola bajo `mutex_` (descarta el más antiguo al superar `max_queue`; `dropped_`) y despierta el hilo con `condition_`; el hilo crea el socket PUB (`SNDHWM = max_queue * 2`, `LINGER = 0`), envía `[topic][payload]` con `ZMQ_DONTWAIT`, cuenta los mensajes entregados a ZeroMQ en `sent_` (`get_sent_count()`, a cero en cada `start()`) y es el único que lo cierra. `send` no hace nada si no está activo. Los errores se emiten como `error_occurred` en `_process`. La configuración (`endpoint`, `bind_socket`, `max_queue`) se captura en `start()`.
- `src/platform/ActivityGuard.{mm,cpp}`: mientras existe, mantiene en macOS una actividad de `NSProcessInfo` (`NSActivityUserInitiatedAllowingIdleSystemSleep | NSActivityLatencyCritical`, compilada con `-fobjc-arc` y enlazada con Foundation) para que App Nap no adormezca el proceso; en las demás plataformas el `.cpp` no hace nada. `ZmqPublisher` y `ZmqSubscriber` crean uno en `start()` (`activity_`) y lo sueltan en `stop()`. `CMakeLists.txt` activa `OBJCXX` solo en Apple.
- `src/stream/ZmqSubscriber.cpp`: modelo de hilos que condiciona cualquier cambio:
  - El contexto ZMQ se crea en `start()` y se destruye en `stop()`. El socket se crea, usa y cierra únicamente dentro de `runThread` (hilo propio). El hilo recibe copias de la configuración; nunca lee propiedades del nodo.
  - El hilo de red solo escribe en `messages_` y `errors_` bajo `mutex_`. Los tipos de Godot (`String`, `PackedByteArray`) y `emit_signal` se usan solo en `_process`, en el hilo principal (máximo `MaxMessagesPerFrame` por frame).
  - Backpressure: `enqueueMessage` descarta el mensaje más antiguo al superar `maxQueue` (cuenta en `dropped_`, expuesto como `get_dropped_count()`). `RCVHWM` se fija en `maxQueue * 2` porque un mensaje puede ocupar dos frames.
  - Mensajes multi-frame: el primer frame es el topic y el último el payload; con un solo frame el topic llega vacío.
  - `stop()` es acotado por `PollTimeoutMs` (100 ms) del `zmq_poll`; `LINGER=0`. Si el hilo muere por error fatal, `start()` llama a `stop()` para recuperar antes de relanzar.
  - La configuración (`endpoint`, `topic`, `bind_socket`, `max_queue`) se captura en `start()`; cambiarla con el nodo activo requiere `stop()` y `start()`.
- `demo/`: proyecto Godot. `Main.gd` conecta `message_received` a `VideoView.push_jpeg`, que decodifica el JPEG y reutiliza el `ImageTexture` si el tamaño no cambia.
- `tmp/` está en `.gitignore` (borradores, p. ej. `titeres.cpp`); no es parte del build.

## Versión

La versión vive solo en `project(... VERSION)` de `CMakeLists.txt`; `include/Version.hpp.in` genera `Version.hpp` en el directorio de build y `TsgExtension` (`get_version()`, `get_libzmq_version()`) la expone a GDScript. Al cambiarla, actualizar `CHANGELOG.md` (Keep a Changelog, SemVer) y crear el tag `vX.Y.Z`. La documentación describe solo el estado actual; el historial va únicamente en `CHANGELOG.md`.

## Convenciones (del proyecto)

- Cabeceras en `include/` con extensión `.hpp`, guardas `#ifndef`/`#define`/`#endif`, Doxygen, strings con comillas dobles. Los includes se agrupan con comentarios (`// own`, `// godot`, `// std`, `// zmq`) y se resuelven desde `include/` (p. ej. `<stream/ZmqSubscriber.hpp>`).
- Miembros y métodos en orden alfabético por ámbito de acceso (constructor y destructor primero en `public`); el orden en el `.cpp` replica el de la declaración en el `.hpp`. Los miembros privados terminan en `_`. Los métodos bindeados a Godot usan snake_case en `_bind_methods`; el C++ usa camelCase.
- Al añadir archivos, agregarlos a `HEADERS`/`SOURCES` en `CMakeLists.txt` (no hay glob).
- Los scripts de `demo/` y `tools/` usan comillas simples y tabs en GDScript.
