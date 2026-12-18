#include <QApplication>
#include <QVariantAnimation>
#include <QElapsedTimer>
#include <QTimer>
#include <cstdio>
int main(int argc,char **argv) {
 QApplication app(argc,argv);
 QVariantAnimation animation;
 animation.setDuration(400);
 animation.setStartValue(0.0);
 animation.setEndValue(1.0);
 QElapsedTimer wall;
 int runs=0, changes=0;
 QObject::connect(&animation,&QVariantAnimation::valueChanged,[&](const QVariant &){++changes;});
 QObject::connect(&animation,&QVariantAnimation::finished,[&]{
   printf("run=%d wall=%lld changes=%d value=%.2f\n",++runs,(long long)wall.elapsed(),changes,animation.currentValue().toDouble());
   if(runs==2) app.quit();
   else QTimer::singleShot(300,&app,[&]{changes=0;wall.start();animation.start();});
 });
 QTimer::singleShot(100,&app,[&]{changes=0;wall.start();animation.start();});
 QTimer::singleShot(6000,&app,[&]{app.exit(2);});
 return app.exec();
}
