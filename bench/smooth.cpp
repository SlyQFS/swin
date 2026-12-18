#include <QApplication>
#include <QTimer>
#include <QAbstractAnimation>
struct Driver:QAnimationDriver{QTimer t;Driver(){t.setTimerType(Qt::PreciseTimer);connect(&t,&QTimer::timeout,this,[this]{advance();});connect(this,&QAnimationDriver::started,this,[this]{t.start(10);});connect(this,&QAnimationDriver::stopped,this,[this]{t.stop();});}};
static void setup(){
 unsetenv("LD_PRELOAD");
 QTimer::singleShot(0,[]{auto driver=new Driver;driver->install();});
}
Q_COREAPP_STARTUP_FUNCTION(setup)
