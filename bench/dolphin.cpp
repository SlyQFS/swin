#include <QGraphicsItem>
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
#include <QScrollBar>
QScrollBar *tracked;
QObject *listView=nullptr;
struct Driver:QAnimationDriver{QTimer t;Driver(){t.setTimerType(Qt::PreciseTimer);connect(&t,&QTimer::timeout,this,[this]{advance();});connect(this,&QAnimationDriver::started,this,[this]{t.start(10);});connect(this,&QAnimationDriver::stopped,this,[this]{t.stop();});}};
struct Mark {double t; int y;};
std::vector<int> positions;
int physical=0,steps=0;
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
 positions.push_back(((Mark*)data)->y);times.push_back(t);delay.push_back(t-((Mark*)data)->t);delete (Mark*)data;wp_presentation_feedback_destroy(f);},
 [](void*data,F*f){dropped++;delete (Mark*)data;wp_presentation_feedback_destroy(f);}
};
void sample(){if(surf){auto f=wp_presentation_feedback(pres,surf);wp_presentation_feedback_add_listener(f,&listener,new Mark{now(),listView?listView->property("scrollOffset").toInt():-1});}}
#include <QGraphicsView>
#include <QScrollBar>
#include <QWheelEvent>
#include <QPointer>
#include <QStyle>
struct Watch:QObject{
 bool pending=false; QPointer<QWidget> vp;
 bool eventFilter(QObject*o,QEvent*e)override{
 if(e->type()==QEvent::Wheel&&e->spontaneous()&&o==vp){physical++;return true;}
 if(o==vp&&e->type()==QEvent::Paint&&!pending){pending=true;sample();QTimer::singleShot(0,this,[this]{pending=false;});}
 return false;
 }
};
void starttest(){
 unsetenv("LD_PRELOAD");
 QTimer::singleShot(1800,[]{
 auto wa=qApp->nativeInterface<QNativeInterface::QWaylandApplication>();if(!wa)return;
 auto d=wa->display();auto r=wl_display_get_registry(d);
 wl_registry_listener reg={[](void*,wl_registry*r,uint32_t id,const char*n,uint32_t){if(!strcmp(n,"wp_presentation"))pres=(wp_presentation*)wl_registry_bind(r,id,&wp_presentation_interface,1);},[](void*,wl_registry*,uint32_t){}};
 wl_registry_add_listener(r,&reg,nullptr);wl_display_roundtrip(d);if(!pres)return;
 for(auto w:QApplication::allWidgets()){
 auto g=qobject_cast<QGraphicsView*>(w);if(!g||!g->isVisible())continue;
 auto bar=g->verticalScrollBar();
 for(auto item:g->scene()->items())if(auto obj=item->toGraphicsObject();obj&&obj->inherits("KItemListView")){listView=obj;fprintf(stderr,"scrollOffset property %d\n",obj->metaObject()->indexOfProperty("scrollOffset"));break;}
 if(qEnvironmentVariableIsSet("FAST_QT")){auto driver=new Driver;driver->install();fprintf(stderr,"10ms driver\n");}
 for(QWidget*parent=g->parentWidget();parent;parent=parent->parentWidget()){auto area=qobject_cast<QAbstractScrollArea*>(parent);if(area&&area->verticalScrollBar()->maximum()>1000){bar=area->verticalScrollBar();break;}}
 fprintf(stderr,"view %s range %d\n",g->metaObject()->className(),bar->maximum());
 if(bar->maximum()<1000){g->window()->close();return;}
 auto win=g->window()->windowHandle();
 auto nw=win->nativeInterface<QNativeInterface::Private::QWaylandWindow>();if(!nw)return;
 tracked=bar;surf=nw->surface();auto vp=g->viewport();auto watch=new Watch;watch->vp=vp;vp->installEventFilter(watch);
 fprintf(stderr,"style %s %.2f Hz\n",qApp->style()->objectName().toUtf8().data(),win->screen()->refreshRate());
 auto timer=new QTimer(g);timer->setTimerType(Qt::PreciseTimer);
 auto anim=new QVariantAnimation(g);anim->setDuration(5000);
 QObject::connect(timer,&QTimer::timeout,g,[=]{
 steps++;QPoint c=bar->rect().center();
 QWheelEvent ev(c,bar->mapToGlobal(c),{},QPoint(0,-120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
 ev.setTimestamp(ulong(now()));QApplication::sendEvent(bar,&ev);
 });
 auto stats=[=](const char*mode){
 fprintf(stderr,"%s position=%d presented=%zu discarded=%d ",mode,bar->value(),times.size(),int(dropped));
 fprintf(stderr,"physical=%d ticks=%d single=%d page=%d lines=%d\n",physical,steps,bar->singleStep(),bar->pageStep(),QApplication::wheelScrollLines());
 for(size_t i=0;i<times.size();i++)fprintf(stderr,"row %.2f %d\n",times[i]-times.front(),positions[i]);
 std::vector<double> gaps;
 for(size_t i=1;i<times.size();i++)if(times[i]-times[i-1]>1)gaps.push_back(times[i]-times[i-1]);
 if(!gaps.empty()){
 std::sort(gaps.begin(),gaps.end());std::sort(delay.begin(),delay.end());
 fprintf(stderr,"unique=%zu span=%.1f gap median=%.2f p95=%.2f max=%.2f over15=%ld paint-to-present median=%.2f p95=%.2f",gaps.size()+1,times.back()-times.front(),gaps[gaps.size()/2],gaps[gaps.size()*95/100],gaps.back(),std::count_if(gaps.begin(),gaps.end(),[](double x){return x>15;}),delay[delay.size()/2],delay[delay.size()*95/100]);}
 fprintf(stderr,"\n");times.clear();delay.clear();dropped=0;
 };
 fprintf(stderr,"start=%d\n",bar->value());bool wheel=qEnvironmentVariableIsSet("TEST_WHEEL");
 if(wheel)timer->start(100);
 else{anim->setStartValue(0);anim->setEndValue(6000);QObject::connect(anim,&QVariantAnimation::valueChanged,g,[=](QVariant v){bar->setValue(v.toInt());});anim->start();}
 QTimer::singleShot(5000,g,[=]{timer->stop();fprintf(stderr,"stop position=%d\n",bar->value());});
 QTimer::singleShot(5300,g,[=]{stats(wheel?"wheel":"continuous");g->window()->close();});
 return;
 }
 });
}
Q_COREAPP_STARTUP_FUNCTION(starttest)
