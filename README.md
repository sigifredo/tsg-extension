# TSG Extension

Extensión GDExtension para Godot 4.5 que recibe mensajes de un socket ZeroMQ SUB y los entrega a GDScript mediante señales. El demo incluido transmite video como JPEG por ZMQ PUB/SUB.

## Requisitos

- Godot 4.5
- CMake 3.16 o superior, `git` y un compilador con soporte de C++23
- Submódulo `godot-cpp` (rama 4.5)
- Conexión a internet en el primer build, para descargar libzmq (no hace falta instalarlo)

## Compilación

```bash
git submodule update --init
cmake -S . -B build/debug
cmake --build build/debug -j 4
```

Para la plantilla de exportación:

```bash
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release -j 4
```

Pasar siempre un número de trabajos a `-j`: sin número se lanzan tantos compiladores como pueda y se agota la RAM al compilar godot-cpp.

En Windows (generador de Visual Studio, multi-config) el tipo de build se elige al compilar con `--config`, y CMake 4 rechaza el `cmake_minimum_required` antiguo de libzmq, por lo que hay que pasar la política mínima (entre comillas en PowerShell, que si no corta el `3.5` por el punto). La DLL queda en `build/<tipo>/bin/<Config>/` y no en `demo/bin/`; Windows no está probado:

```powershell
cmake -S . -B build/release "-DCMAKE_POLICY_VERSION_MINIMUM=3.5"
cmake --build build/release --config Release -j 4
```

Debug compila contra `template_debug` (la que carga el editor) y Release contra `template_release`. Se puede forzar otra plantilla con `-DGODOTCPP_TARGET=editor`.

libzmq 4.3.5 se compila desde fuentes como biblioteca estática mínima (sin libsodium, norm, pgm, gssapi ni libbsd), por lo que no hay cifrado CURVE. En Linux, libstdc++ y libgcc también se enlazan de forma estática: el `.so` solo depende de `libc` y `libm`.

La biblioteca se escribe en `demo/bin/` como `libtsg_extension.<plataforma>.<template>.<arch>.<so|dylib>`, el nombre que espera `demo/bin/tsg_extension.gdextension`. Ese archivo declara Linux y macOS, ambos en x86_64 y arm64; Windows no está declarado. Solo Linux x86_64 está probado.

## Versión

La versión (SemVer) se define solo en `project(... VERSION x.y.z)` de `CMakeLists.txt`. CMake genera `Version.hpp` con ella y la clase `TsgExtension` la expone a GDScript:

```gdscript
print(TsgExtension.get_version())         # p. ej. "0.11.0"
print(TsgExtension.get_libzmq_version())  # versión de libzmq enlazada, p. ej. "4.3.5"
```

El historial de cambios está en `CHANGELOG.md` y cada versión publicada lleva un tag anotado `vX.Y.Z`.

## Nodo `ZmqPublisher`

Hereda de `Node`. Publica en un hilo propio mensajes de dos frames, `[topic][payload]`, el mismo framing que recibe `ZmqSubscriber`.

| Propiedad     | Por defecto     | Descripción                                                          |
| ------------- | --------------- | -------------------------------------------------------------------- |
| `endpoint`    | `tcp://*:5556`  | Dirección ZeroMQ                                                     |
| `bind_socket` | `true`          | `true` hace `bind`, `false` hace `connect`                           |
| `max_queue`   | `2`             | Mensajes pendientes máximos; al excederlo se descarta el más antiguo |
| `auto_start`  | `false`         | Inicia en `_ready`                                                   |

Métodos: `start()`, `stop()`, `is_running()`, `get_dropped_count()`, `get_sent_count()` (mensajes que el hilo entregó a ZeroMQ desde el último `start()`), `send(topic: String, payload: PackedByteArray)`. Señal: `error_occurred(message: String)`. La configuración se captura en `start()`.

## Nodo `ZmqSubscriber`

Hereda de `Node`. Recibe en un hilo propio y emite las señales en el hilo principal, durante `_process`.

| Propiedad     | Por defecto            | Descripción                                                          |
| ------------- | ---------------------- | -------------------------------------------------------------------- |
| `endpoint`    | `tcp://127.0.0.1:5555` | Dirección ZeroMQ                                                     |
| `topic`       | `""`                   | Prefijo de suscripción; vacío recibe todo                            |
| `bind_socket` | `false`                | `true` hace `bind`, `false` hace `connect`                           |
| `max_queue`   | `2`                    | Mensajes pendientes máximos; al excederlo se descarta el más antiguo |
| `auto_start`  | `true`                 | Inicia en `_ready`                                                   |

Métodos: `start()`, `stop()`, `is_running()`, `get_dropped_count()`.

Señales:

- `message_received(topic: String, payload: PackedByteArray)`
- `error_occurred(message: String)`

En un mensaje de varios frames, el primero es el topic y el último el payload. Un mensaje de un solo frame llega con topic vacío. La configuración se captura en `start()`: para cambiarla con el nodo activo hay que llamar a `stop()` y luego a `start()`.

```gdscript
@onready var _subscriber: ZmqSubscriber = $ZmqSubscriber

func _ready() -> void:
	_subscriber.message_received.connect(_on_message_received)

func _on_message_received(topic: String, payload: PackedByteArray) -> void:
	pass
```

## macOS: App Nap

Mientras un `ZmqPublisher` o un `ZmqSubscriber` está activo (entre `start()` y `stop()`), la extensión mantiene en macOS una actividad de `NSProcessInfo` con latencia crítica. Así App Nap no espacia los temporizadores ni los hilos de una aplicación con la ventana oculta o sin foco. No evita que Godot deje de dibujar una ventana totalmente tapada: un publicador que toma sus cuadros del viewport necesita que la ventana se siga dibujando. En las demás plataformas no hace nada.

## Demo

1. Compilar la extensión.
2. Abrir `demo/` en Godot 4.5 y ejecutar la escena `Main`.
3. Publicar JPEG en `tcp://127.0.0.1:5555`. Cualquier publicador PUB que haga `bind` en ese endpoint sirve. Con el script de prueba local `tools/PublishJpeg.py` (requiere `pyzmq`):

```bash
python tools/PublishJpeg.py --path tools/samples --fps 30
python tools/PublishJpeg.py --camera --fps 15        # requiere opencv-python-headless
```

`PublishJpeg.py` admite además `--topic`, `--stamp` (hora de envío como topic, para medir latencia) y `--corrupt-every N` (inyecta payloads inválidos).

`Main.gd` conecta `message_received` con `VideoView.push_jpeg`, que decodifica el JPEG y reutiliza el `ImageTexture` mientras el tamaño no cambie.

## Estructura

```
include/            cabeceras (.hpp) y Version.hpp.in (plantilla de la versión)
src/                implementación; RegisterTypes.cpp contiene el punto de entrada TsgExtensionInit
cmake/              opciones de build (build.cmake) y dependencias (deps.cmake)
demo/               proyecto Godot de prueba
godot-cpp/          submódulo
CHANGELOG.md        historial de versiones
```
