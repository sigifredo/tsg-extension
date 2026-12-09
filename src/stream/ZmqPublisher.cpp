// own
#include <stream/ZmqPublisher.hpp>

// godot
#include <godot_cpp/variant/utility_functions.hpp>

// std
#include <algorithm>
#include <chrono>
#include <cstring>
#include <utility>

// zmq
#include <zmq.h>

using namespace godot;

namespace
{
    // Espera máxima del hilo sin mensajes en milisegundos; acota la latencia de stop().
    const long WaitTimeoutMs = 100;
}

ZmqPublisher::ZmqPublisher()
{
    alive_ = false;
    autoStart_ = false;
    bindSocket_ = true;
    context_ = nullptr;
    dropped_ = 0;
    endpoint_ = "tcp://*:5556";
    maxQueue_ = 2;
    sent_ = 0;
    stopRequested_ = false;
}

ZmqPublisher::~ZmqPublisher()
{
    stop();
}

void ZmqPublisher::_exit_tree()
{
    stop();
}

void ZmqPublisher::_process(double delta)
{
    std::vector<std::string> errors;

    {
        std::lock_guard<std::mutex> lock(mutex_);

        while (!errors_.empty())
        {
            errors.push_back(std::move(errors_.front()));
            errors_.pop_front();
        }
    }

    for (const std::string &error : errors)
        emit_signal("error_occurred", String::utf8(error.c_str(), error.size()));
}

void ZmqPublisher::_ready()
{
    set_process(true);

    if (autoStart_)
        start();
}

void ZmqPublisher::sendMessage(const String &topic, const PackedByteArray &payload)
{
    if (!alive_.load())
        return;

    Message message;
    const CharString topicUtf8 = topic.utf8();
    message.topic.assign(topicUtf8.get_data(), static_cast<size_t>(topicUtf8.length()));
    message.payload.resize(static_cast<size_t>(payload.size()));

    if (payload.size() > 0)
        std::memcpy(message.payload.data(), payload.ptr(), message.payload.size());

    {
        std::lock_guard<std::mutex> lock(mutex_);
        messages_.push_back(std::move(message));

        while (static_cast<int>(messages_.size()) > maxQueue_)
        {
            messages_.pop_front();
            dropped_++;
        }
    }

    condition_.notify_one();
}

void ZmqPublisher::setMaxQueue(int maxQueue)
{
    std::lock_guard<std::mutex> lock(mutex_);
    maxQueue_ = std::max(1, maxQueue);
}

void ZmqPublisher::start()
{
    if (thread_.joinable())
    {
        if (alive_.load())
            return;

        // El hilo terminó por un error fatal: se recupera antes de relanzar.
        stop();
    }

    context_ = zmq_ctx_new();

    if (!context_)
    {
        String message = String("ZmqPublisher: zmq_ctx_new falló: ") + String::utf8(zmq_strerror(zmq_errno()));
        UtilityFunctions::push_error(message);
        emit_signal("error_occurred", message);
        return;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        messages_.clear();
        errors_.clear();
    }

    // Sin esto macOS adormece el proceso cuando su ventana queda oculta o sin foco y el flujo se degrada.
    activity_ = std::make_unique<ActivityGuard>("ZmqPublisher activo");

    dropped_ = 0;
    sent_ = 0;
    stopRequested_ = false;
    alive_ = true;

    const std::string endpoint = endpoint_.utf8().get_data();
    const bool bind = bindSocket_;
    const int maxQueue = maxQueue_;
    void *context = context_;

    thread_ = std::thread([this, context, endpoint, bind, maxQueue]()
    {
        runThread(context, endpoint, bind, maxQueue);
        alive_ = false;
    });

    UtilityFunctions::print("ZmqPublisher: iniciado en ", endpoint_, bind ? " (bind)" : " (connect)");
}

void ZmqPublisher::stop()
{
    stopRequested_ = true;
    condition_.notify_all();

    if (thread_.joinable())
        thread_.join();

    if (context_)
    {
        zmq_ctx_term(context_);
        context_ = nullptr;
    }

    activity_.reset();
    alive_ = false;
}

void ZmqPublisher::_bind_methods()
{
    ClassDB::bind_method(D_METHOD("start"), &ZmqPublisher::start);
    ClassDB::bind_method(D_METHOD("stop"), &ZmqPublisher::stop);
    ClassDB::bind_method(D_METHOD("is_running"), &ZmqPublisher::isRunning);
    ClassDB::bind_method(D_METHOD("get_dropped_count"), &ZmqPublisher::droppedCount);
    ClassDB::bind_method(D_METHOD("get_sent_count"), &ZmqPublisher::sentCount);
    ClassDB::bind_method(D_METHOD("send", "topic", "payload"), &ZmqPublisher::sendMessage);

    ClassDB::bind_method(D_METHOD("set_endpoint", "endpoint"), &ZmqPublisher::setEndpoint);
    ClassDB::bind_method(D_METHOD("get_endpoint"), &ZmqPublisher::endpoint);
    ClassDB::bind_method(D_METHOD("set_bind_socket", "bind_socket"), &ZmqPublisher::setBindSocket);
    ClassDB::bind_method(D_METHOD("get_bind_socket"), &ZmqPublisher::bindSocket);
    ClassDB::bind_method(D_METHOD("set_max_queue", "max_queue"), &ZmqPublisher::setMaxQueue);
    ClassDB::bind_method(D_METHOD("get_max_queue"), &ZmqPublisher::maxQueue);
    ClassDB::bind_method(D_METHOD("set_auto_start", "auto_start"), &ZmqPublisher::setAutoStart);
    ClassDB::bind_method(D_METHOD("get_auto_start"), &ZmqPublisher::autoStart);

    ADD_PROPERTY(PropertyInfo(Variant::STRING, "endpoint"), "set_endpoint", "get_endpoint");
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "bind_socket"), "set_bind_socket", "get_bind_socket");
    ADD_PROPERTY(PropertyInfo(Variant::INT, "max_queue", PROPERTY_HINT_RANGE, "1,64,1,or_greater"), "set_max_queue", "get_max_queue");
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_start"), "set_auto_start", "get_auto_start");

    ADD_SIGNAL(MethodInfo("error_occurred", PropertyInfo(Variant::STRING, "message")));
}

void ZmqPublisher::enqueueError(const std::string &message)
{
    std::lock_guard<std::mutex> lock(mutex_);
    errors_.push_back(message);
}

void ZmqPublisher::runThread(void *context, const std::string &endpoint, bool bind, int maxQueue)
{
    void *socket = zmq_socket(context, ZMQ_PUB);

    if (!socket)
    {
        enqueueError(std::string("zmq_socket falló: ") + zmq_strerror(zmq_errno()));
        return;
    }

    // Cada mensaje ocupa dos frames (topic y payload).
    int linger = 0;
    int highWaterMark = std::max(1, maxQueue) * 2;
    zmq_setsockopt(socket, ZMQ_LINGER, &linger, sizeof(linger));
    zmq_setsockopt(socket, ZMQ_SNDHWM, &highWaterMark, sizeof(highWaterMark));

    bool ready = (bind ? zmq_bind(socket, endpoint.c_str()) : zmq_connect(socket, endpoint.c_str())) == 0;

    if (!ready)
        enqueueError(std::string(bind ? "zmq_bind" : "zmq_connect") + " falló en '" + endpoint + "': " + zmq_strerror(zmq_errno()));

    while (ready && !stopRequested_.load())
    {
        Message message;

        {
            std::unique_lock<std::mutex> lock(mutex_);
            condition_.wait_for(lock, std::chrono::milliseconds(WaitTimeoutMs), [this]()
            {
                return stopRequested_.load() || !messages_.empty();
            });

            if (stopRequested_.load())
                break;

            if (messages_.empty())
                continue;

            message = std::move(messages_.front());
            messages_.pop_front();
        }

        // PUB no bloquea: si no hay suscriptores o la cola está llena, ZMQ descarta.
        if (zmq_send(socket, message.topic.data(), message.topic.size(), ZMQ_SNDMORE | ZMQ_DONTWAIT) < 0)
            continue;

        if (zmq_send(socket, message.payload.data(), message.payload.size(), ZMQ_DONTWAIT) < 0)
            enqueueError(std::string("zmq_send falló: ") + zmq_strerror(zmq_errno()));
        else
            sent_++;
    }

    zmq_close(socket);
}
