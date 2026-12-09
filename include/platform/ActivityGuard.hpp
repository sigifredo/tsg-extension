#ifndef PLATFORM_ACTIVITYGUARD_HPP
#define PLATFORM_ACTIVITYGUARD_HPP

/**
 * Pide al sistema que no adormezca el proceso mientras el objeto exista.
 *
 * En macOS mantiene una actividad de `NSProcessInfo` (con latencia crítica),
 * con lo que App Nap no espacia los temporizadores ni los hilos de una
 * aplicación oculta o sin foco, y la emisión o la recepción por ZMQ no se
 * degrada. En las demás plataformas no hace nada.
 */
class ActivityGuard
{
public:
    /**
     * @param reason Texto que el sistema muestra como motivo de la actividad.
     */
    explicit ActivityGuard(const char *reason);
    ~ActivityGuard();

    ActivityGuard(const ActivityGuard &) = delete;
    ActivityGuard &operator=(const ActivityGuard &) = delete;

private:
    void *token_;
};

#endif
