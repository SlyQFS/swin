#include <memory>
#include <QApplication>
#include <QQuickWindow>
#include <QWidget>
#include <QPainter>
#include <QVariantAnimation>
#include <QTimer>
#include <QScreen>
#include <qpa/qplatformwindow_p.h>
#include "p.h"
#include <vector>
#include <algorithm>
#include <atomic>
using F=struct wp_presentation_feedback;
wp_presentation *pres=nullptr;
wl_surface *surf=nullptr;
double now(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return 1000.*t.tv_sec+t.tv_nsec/1e6;}
std::vector<double> times,delay;
std::atomic<int> dropped=0;
struct wp_presentation_feedback_listener listener={
 [](void*,F*,wl_output*){},
 [](void* data,F*f,uint32_t h,uint32_t l,uint32_t ns,uint32_t,uint32_t,uint32_t,uint32_t){
 double t=(h*4294967296.+l)*1000+ns/1e6;
 times.push_back(t);delay.push_back(t-*(double*)data);delete (double*)data;wp_presentation_feedback_destroy(f);},
 [](void*data,F*f){dropped++;delete (double*)data;wp_presentation_feedback_destroy(f);}
};
void sample(){if(surf){auto f=wp_presentation_feedback(pres,surf);wp_presentation_feedback_add_listener(f,&listener,new double(now()));}}
#include <QQuickWidget>
#include <QQuickItem>
#include <QPropertyAnimation>
#include <QWheelEvent>
QQuickItem *findList(QQuickItem *it){
 if(!it || !it->isVisible())return nullptr;
 if(it->inherits("QQuickFlickable")&&it->property("contentHeight").toDouble()-it->height()>300)return it;
 for(auto child:it->childItems())if(auto item=findList(child))return item;
 return nullptr;
}
void setupTest(){
 qunsetenv("LD_PRELOAD");
 QTimer::singleShot(1600,[]{
 QTimer::singleShot(5200,qApp,&QCoreApplication::quit);
 auto wa=qApp->nativeInterface<QNativeInterface::QWaylandApplication>();if(!wa)return;
 auto d=wa->display();auto r=wl_display_get_registry(d);
 wl_registry_listener reg={[](void*,wl_registry*r,uint32_t id,const char*n,uint32_t){if(!strcmp(n,"wp_presentation"))pres=(wp_presentation*)wl_registry_bind(r,id,&wp_presentation_interface,1);},[](void*,wl_registry*,uint32_t){}};
 wl_registry_add_listener(r,&reg,nullptr);wl_display_roundtrip(d);if(!pres)return;
 for(auto w:QApplication::allWidgets()){
 auto q=qobject_cast<QQuickWidget*>(w);if(!q||!q->isVisible())continue;
 auto item=findList(q->rootObject());if(!item)continue;
 auto win=q->window()->windowHandle();
 auto nw=win->nativeInterface<QNativeInterface::Private::QWaylandWindow>();if(!nw)return;
 surf=nw->surface();if(!surf)return;
 auto length=std::min(2400.,item->property("contentHeight").toDouble()-item->height());
 fprintf(stderr,"TEST %s QtQuickWidget %.2f Hz %.0f px\n",item->metaObject()->className(),win->screen()->refreshRate(),length);
 QObject::connect(q->quickWindow(),&QQuickWindow::afterRendering,q,[]{sample();},Qt::DirectConnection);
 auto high=std::make_shared<double>(0);
 QObject::connect(q->quickWindow(),&QQuickWindow::afterAnimating,q,[=]{*high=std::max(*high,item->property("contentY").toDouble());});
 auto anim=new QPropertyAnimation(item,"contentY",item);
 anim->setDuration(4000);anim->setStartValue(0.);anim->setEndValue(length);if(!qEnvironmentVariableIsSet("WHEEL"))anim->start();
 else {
 auto timer=new QTimer(item);timer->setTimerType(Qt::PreciseTimer);
 QObject::connect(timer,&QTimer::timeout,item,[=]{
 auto center=item->mapToScene(item->boundingRect().center());
 static int tick=0;
 QWheelEvent ev(center,q->mapToGlobal(center.toPoint()),{},QPoint(0,(tick++/4)%2?120:-120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
 ev.setTimestamp(ulong(now()));QApplication::sendEvent(q,&ev);if(tick==32)timer->stop();
 });
 timer->start(125);
 }
 QTimer::singleShot(4550,q,[=]{
 fprintf(stderr,"TEST peak %.0f\n",*high);std::vector<double> gaps;
 for(size_t i=1;i<times.size();i++)if(times[i]-times[i-1]>1)gaps.push_back(times[i]-times[i-1]);
 if(gaps.size()>10){
 std::sort(gaps.begin(),gaps.end());std::sort(delay.begin(),delay.end());
 fprintf(stderr,"TEST end=%.0f frames=%zu span=%.1f p95=%.2f max=%.2f over15=%ld render-to-present=%.2f discarded=%d\n",item->property("contentY").toDouble(),gaps.size()+1,times.back()-times.front(),gaps[gaps.size()*95/100],gaps.back(),std::count_if(gaps.begin(),gaps.end(),[](double x){return x>15;}),delay[delay.size()/2],int(dropped));}
 qApp->quit();});return;
 }
 fprintf(stderr,"TEST no visible scrollable QQuickWidget\n");qApp->quit();
 });
}
Q_COREAPP_STARTUP_FUNCTION(setupTest)
