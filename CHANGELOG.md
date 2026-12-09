# Changelog

Todos los cambios notables de este proyecto se documentan en este archivo.

El formato sigue las convenciones de [Keep a Changelog](https://keepachangelog.com/es-ES/1.1.0/) y el proyecto adhiere a [Versionado Semántico](https://semver.org/lang/es/).

La versión 1.0.0 no se publicará hasta probar la extensión en Linux, Windows y macOS; mientras tanto se usan versiones 0.x.

## [0.11.0]

### Añadido

- `ZmqPublisher.get_sent_count()`: mensajes que el hilo de red entregó a ZeroMQ desde el último `start()`; permite saber si un publicador está enviando.
- En macOS, `ZmqPublisher` y `ZmqSubscriber` mantienen una actividad de `NSProcessInfo` (latencia crítica) mientras están activos, para que App Nap no adormezca una aplicación con la ventana oculta o sin foco. La biblioteca de macOS enlaza ahora con Foundation.

## [0.10.0]

### Añadido

- Nodo `ZmqPublisher`: publica mensajes `[topic][payload]` por un socket ZeroMQ PUB desde un hilo propio. `send(topic, payload)` copia y encola el mensaje; la cola está acotada (`max_queue`, descarta el más antiguo) y hay contador de descartados y señal `error_occurred`.

### Corregido

- En Linux, la biblioteca ya no exporta los símbolos de libstdc++, libgcc, libzmq ni godot-cpp (`--exclude-libs`). Al exportarlos, el cargador los mezclaba con los de la libstdc++ del proceso anfitrión y libzmq se caía con un fallo de segmentación al formatear texto con iostream en cuanto se establecía una conexión (por ejemplo al aceptar un suscriptor en un `ZmqPublisher` o al conectar un `ZmqSubscriber` con un publicador vivo).

## [0.9.0]

### Añadido

- Nodo `ZmqSubscriber`: recibe mensajes de un socket ZeroMQ SUB en un hilo propio y los entrega a GDScript por las señales `message_received` y `error_occurred`, con cola acotada (`max_queue`) y contador de mensajes descartados.
- Clase `TsgExtension` con los métodos estáticos `get_version()` y `get_libzmq_version()`; la versión se define solo en `project()` de `CMakeLists.txt` y se propaga mediante `Version.hpp` generado.
- Demo en `demo/` que muestra video JPEG recibido por ZMQ PUB/SUB.
- Declaración de bibliotecas para Linux y macOS (x86_64 y arm64) en `tsg_extension.gdextension`; solo Linux x86_64 está probado.

### Cambiado

- El proyecto pasa a llamarse **TSG Extension** (antes `zmq_stream`): archivo `.gdextension`, símbolo de entrada `TsgExtensionInit`, target de CMake y biblioteca `libtsg_extension`.
- libzmq 4.3.5 se descarga con FetchContent y se enlaza de forma estática y mínima; en Linux libstdc++ y libgcc también van estáticas, por lo que la biblioteca solo depende de libc y libm.
