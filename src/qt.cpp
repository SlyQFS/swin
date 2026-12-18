#include <QApplication>
#include <QChronoTimer>
#include <QTimer>
#include <QAbstractAnimation>
#include <QWindow>
#include <QScreen>
#include <QPointer>
extern "C" qint64 sly_period(double,double);

class Driver final : public QAnimationDriver {
    QTimer whole;
    QChronoTimer fractional;
    QPointer<QScreen> screen;
    QMetaObject::Connection rateChanged, moved;
    double requested;
    const int speed;
    qint64 period = 0;
    void stopTimers() { whole.stop(); fractional.stop(); }
    void arm() {
        if (period % 1000000 == 0) whole.start(int(period / 1000000));
        else { fractional.setInterval(std::chrono::nanoseconds(period)); fractional.start(); }
    }
    void updatePeriod() {
        auto ns = sly_period(screen ? screen->refreshRate() : 0, requested);
        if (ns == period) return;
        period = ns;
        if (isRunning()) { stopTimers(); arm(); }
        if (qEnvironmentVariableIsSet("SLY_DEBUG"))
            fprintf(stderr,"Sly Smooth: %lld ns (%s)\n", (long long)ns,
                    ns % 1000000 ? "fractional" : "whole");
    }
    void follow(QScreen *s) {
        disconnect(rateChanged);
        screen = s;
        if(s) rateChanged = connect(s,&QScreen::refreshRateChanged,this,&Driver::updatePeriod);
        updatePeriod();
    }
    void focus(QWindow *w) {
        disconnect(moved);
        if(w) connectWindow(w);
        else if(!screen) follow(QGuiApplication::primaryScreen());
    }
    void connectWindow(QWindow *w) {
        moved = connect(w,&QWindow::screenChanged,this,&Driver::follow);
        follow(w->screen());
    }
public:
    qint64 elapsed() const override {
        return QAnimationDriver::elapsed() * speed / 100;
    }
    Driver(double rate, int percent):requested(rate), speed(percent) {
        whole.setTimerType(Qt::PreciseTimer);
        fractional.setTimerType(Qt::PreciseTimer);
        connect(&whole,&QTimer::timeout,this,[this]{advance();});
        connect(&fractional,&QChronoTimer::timeout,this,[this]{advance();});
        connect(this,&QAnimationDriver::started,this,&Driver::arm);
        connect(this,&QAnimationDriver::stopped,this,&Driver::stopTimers);
        connect(qApp,&QGuiApplication::focusWindowChanged,this,&Driver::focus);
        focus(QGuiApplication::focusWindow());
    }
};
static void setup(){
    auto rate=qEnvironmentVariable("SLY_RATE").toDouble();
    const int percent = qEnvironmentVariableIntValue("SLY_ANIMATION_SPEED");
    qunsetenv("SLY_ANIMATION_SPEED");
    qunsetenv("LD_PRELOAD");
    qunsetenv("SLY_RATE");
    QTimer::singleShot(0,[rate,percent]{
        if(!qobject_cast<QApplication*>(QCoreApplication::instance())) return;
        auto driver=new Driver(rate, percent >= 50 && percent <= 200 ? percent : 100);
        driver->install();
    });
}
Q_COREAPP_STARTUP_FUNCTION(setup)
