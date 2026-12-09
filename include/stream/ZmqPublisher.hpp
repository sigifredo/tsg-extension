#ifndef STREAM_ZMQPUBLISHER_HPP
#define STREAM_ZMQPUBLISHER_HPP

// own
#include <platform/ActivityGuard.hpp>

// godot
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/string.hpp>

// std
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

/**
 * Publica mensajes por un socket ZeroMQ PUB desde un hilo propio.
 *
 * Cada mensaje sale en dos frames, `[topic][payload]`, el mismo framing que
 * camera-bridge, así que lo recibe un `ZmqSubscriber` o cualquier SUB.
 *
 * `send()` copia el payload y lo encola en el hilo principal; el hilo de red
 * lo envía. Si la cola supera `maxQueue` se descarta el mensaje más antiguo
 * (cuenta en `droppedCount()`). Usa la C-API de libzmq: el contexto se crea en
 * `start()` y se destruye en `stop()` o el destructor; el socket se crea, se
 * usa y se cierra dentro del hilo. Los tipos de Godot y las señales se usan
 * solo en el hilo principal.
 */
class ZmqPublisher : public godot::Node
{
    GDCLASS(ZmqPublisher, godot::Node)

public:
    ZmqPublisher();
    ~ZmqPublisher() override;

    void _exit_tree() override;
    void _process(double delta) override;
    void _ready() override;

    bool autoStart() const;
    bool bindSocket() const;
    int64_t droppedCount() const;
    godot::String endpoint() const;
    bool isRunning() const;
    int maxQueue() const;

    /**
     * Encola un mensaje `[topic][payload]`. No hace nada si el publicador no
     * está activo.
     */
    void sendMessage(const godot::String &topic, const godot::PackedByteArray &payload);

    /**
     * Mensajes que el hilo de red entregó a ZeroMQ desde el último `start()`.
     * Con un suscriptor conectado equivalen a los mensajes enviados; sin él,
     * ZeroMQ los descarta igual y también cuentan.
     */
    int64_t sentCount() const;

    void setAutoStart(bool autoStart);
    void setBindSocket(bool bindSocket);
    void setEndpoint(const godot::String &endpoint);
    void setMaxQueue(int maxQueue);

    /**
     * Crea el contexto y lanza el hilo de envío. No hace nada si ya está
     * activo.
     */
    void start();

    /**
     * Detiene el hilo, cierra el socket y destruye el contexto.
     */
    void stop();

protected:
    static void _bind_methods();

private:
    /**
     * Elemento de la cola entre el hilo principal y el hilo de red.
     */
    struct Message
    {
        std::vector<uint8_t> payload;
        std::string topic;
    };

    std::unique_ptr<ActivityGuard> activity_;
    std::atomic<bool> alive_;
    bool autoStart_;
    bool bindSocket_;
    std::condition_variable condition_;
    void *context_;
    std::atomic<int64_t> dropped_;
    godot::String endpoint_;
    std::deque<std::string> errors_;
    int maxQueue_;
    std::deque<Message> messages_;
    mutable std::mutex mutex_;
    std::atomic<int64_t> sent_;
    std::atomic<bool> stopRequested_;
    std::thread thread_;

    /**
     * Encola un error para emitirlo en el hilo principal.
     */
    void enqueueError(const std::string &message);

    /**
     * Cuerpo del hilo: crea, usa y cierra el socket. Recibe copias de la
     * configuración para no leer propiedades desde otro hilo.
     */
    void runThread(void *context, const std::string &endpoint, bool bind, int maxQueue);
};

inline bool ZmqPublisher::autoStart() const { return autoStart_; }
inline bool ZmqPublisher::bindSocket() const { return bindSocket_; }
inline int64_t ZmqPublisher::droppedCount() const { return dropped_.load(); }
inline godot::String ZmqPublisher::endpoint() const { return endpoint_; }
inline bool ZmqPublisher::isRunning() const { return alive_.load(); }
inline int ZmqPublisher::maxQueue() const { return maxQueue_; }
inline int64_t ZmqPublisher::sentCount() const { return sent_.load(); }
inline void ZmqPublisher::setAutoStart(bool autoStart) { autoStart_ = autoStart; }
inline void ZmqPublisher::setBindSocket(bool bindSocket) { bindSocket_ = bindSocket; }
inline void ZmqPublisher::setEndpoint(const godot::String &endpoint) { endpoint_ = endpoint; }

#endif
