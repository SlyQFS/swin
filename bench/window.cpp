#include <QThread>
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
struct W:QWidget{
 int x=0;
 void paintEvent(QPaintEvent*)override{QPainter p(this);p.fillRect(rect(),QColor("#1e1e2e"));p.fillRect(x,12,35,38,QColor("#cba6f7"));sample();}
};
int main(int argc,char**argv){
 QApplication a(argc,argv);
 auto wa=a.nativeInterface<QNativeInterface::QWaylandApplication>();if(!wa)return 2;
 auto d=wa->display();auto r=wl_display_get_registry(d);
 wl_registry_listener reg={[](void*,wl_registry*r,uint32_t id,const char*n,uint32_t){if(!strcmp(n,"wp_presentation"))pres=(wp_presentation*)wl_registry_bind(r,id,&wp_presentation_interface,1);},[](void*,wl_registry*,uint32_t){}};
 wl_registry_add_listener(r,&reg,nullptr);wl_display_roundtrip(d);if(!pres)return 3;
 bool quick=QString(argv[1])=="Quick";W w;QQuickWindow q;QVariantAnimation anim;
 w.setWindowFlags(Qt::WindowStaysOnTopHint|Qt::WindowDoesNotAcceptFocus);w.resize(340,64);w.winId();QWindow*win=quick?(QWindow*)&q:w.windowHandle();
 win->setTitle("Qt timing");win->resize(340,64);win->setFlag(Qt::WindowDoesNotAcceptFocus);win->setFlag(Qt::WindowStaysOnTopHint);win->create();
 if(quick)q.setColor(QColor("#1e1e2e"));
 if(quick)q.show();else w.show();
 QTimer::singleShot(350,[&](){
 auto nw=win->nativeInterface<QNativeInterface::Private::QWaylandWindow>();if(!nw||!nw->surface())exit(4);surf=nw->surface();
 if(quick)QObject::connect(&q,&QQuickWindow::afterRendering,&q,[]{static std::atomic<bool> once=false;if(!once.exchange(true))fprintf(stderr,"render loop thread=%s\n",QThread::isMainThread()?"gui":"worker");sample();},Qt::DirectConnection);
 anim.setStartValue(0);anim.setEndValue(300);anim.setDuration(1000);anim.setLoopCount(5);
 QObject::connect(&anim,&QVariantAnimation::valueChanged,[&](QVariant v){if(quick){q.setColor(QColor(30,30+v.toInt()/15,46));q.update();}else{w.x=v.toInt();w.update();}});
 anim.start();});
 QTimer::singleShot(5600,&a,&QApplication::quit);a.exec();
 printf("%s %.2f Hz frames=%zu discarded=%d\n",argv[1],win->screen()->refreshRate(),times.size(),int(dropped));
 if(times.size()<20)return 5;
 std::vector<double> gaps;for(size_t i=10;i<times.size();i++)gaps.push_back(times[i]-times[i-1]);
 auto stats=[](auto v){std::sort(v.begin(),v.end());printf("median %.2f p95 %.2f ms\n",v[v.size()/2],v[v.size()*95/100]);};
 printf("span %.1f ms ",times.back()-times.front());printf("interval >15ms %ld ",std::count_if(gaps.begin(),gaps.end(),[](double x){return x>15;}));stats(gaps);printf("render marker to presentation ");stats(delay);
}
