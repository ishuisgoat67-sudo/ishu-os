// Ishu Desktop shell v2: liquid glass, animations, multitasking, core apps.
// Original code for Ishu OS. Qt Widgets + Xlib. One binary, many modes.
#include <QApplication>
#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QLineEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QScrollArea>
#include <QProcess>
#include <QTimer>
#include <QDateTime>
#include <QFile>
#include <QDir>
#include <QDirIterator>
#include <QScreen>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QSlider>
#include <QComboBox>
#include <QMessageBox>
#include <QListWidget>
#include <QTableWidget>
#include <QHeaderView>
#include <QTextEdit>
#include <QProgressBar>
#include <QStackedWidget>
#include <QIcon>
#include <QPixmap>
#include <QRegularExpression>
#include <QFileInfo>
#include <QPropertyAnimation>
#include <QParallelAnimationGroup>
#include <QGraphicsOpacityEffect>
#include <QPointer>
#include <QClipboard>
#include <QMimeData>
#include <QMenu>
#include <QAction>
#include <QStorageInfo>
#include <QElapsedTimer>
#include <QThread>
#include <cmath>
#include <unistd.h>
#include <csignal>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
extern "C" {
#include <security/pam_appl.h>
}

// ---------- config ----------
static QString homeDir(){ return QDir::homePath(); }
static QString cfgDir(){ return homeDir()+"/.config/ishu"; }
static QString readCfg(const QString &name, const QString &def){
    QFile f(cfgDir()+"/"+name);
    if(f.open(QIODevice::ReadOnly)){ QString s=QString(f.readAll()).trimmed(); if(!s.isEmpty()) return s; }
    return def;
}
static void writeCfg(const QString &name, const QString &val){
    QDir().mkpath(cfgDir());
    QFile f(cfgDir()+"/"+name); if(f.open(QIODevice::WriteOnly)) f.write((val+"\n").toUtf8());
}
static bool darkMode(){ return readCfg("theme","dark")!="light"; }
static bool animOn(){ return readCfg("animations","on")=="on"; }
static bool effectsOn(){ return readCfg("effects","on")=="on"; }
static long memTotalKB(){
    QFile f("/proc/meminfo"); if(!f.open(QIODevice::ReadOnly)) return 0;
    auto m=QRegularExpression("MemTotal:\\s*(\\d+)").match(QString(f.readAll()));
    return m.hasMatch()? m.captured(1).toLong():0;
}
static bool lowMem(){ return memTotalKB()>0 && memTotalKB()<1600000; }
static void reloadShell(){ QProcess::execute("pkill", {"-USR1","-f","ishu-shell (desktop|bar|dock|wallpaper)"}); }
static void setDark(bool d){ writeCfg("theme", d?"dark":"light"); reloadShell(); }
static QString wallpaperPath(){
    QString c=readCfg("wallpaper","");
    if(!c.isEmpty() && QFile::exists(c)) return c;
    return darkMode()? "/usr/share/ishu/wallpaper-dark.png" : "/usr/share/ishu/wallpaper-light.png";
}
static QString wallpaperBlurPath(){
    QString p=wallpaperPath();
    QString b=p; b.replace(".png","-blur.png");
    if(QFile::exists(b)) return b;
    return "/usr/share/ishu/wallpaper-blur.png";
}
static void launch(const QString &cmd){
    QString c=cmd; c.remove(QRegularExpression("%[fFuUdDnNickvm]"));
    QProcess::startDetached("/bin/sh", {"-c", c.trimmed()+" >/dev/null 2>&1"});
}
static QString runOut(const QString &prog, const QStringList &args, int ms=4000){
    QProcess p; p.start(prog,args); p.waitForFinished(ms);
    return QString::fromUtf8(p.readAllStandardOutput());
}
static void playSound(const QString &name){
    if(readCfg("sounds","on")!="on") return;
    launch("aplay -q /usr/share/ishu/sounds/"+name+".wav");
}
static bool wifiAvailable(){ return QFile::exists("/run/iwd") || QFile::exists("/var/run/iwd"); }
static QString wifiShow(){
    if(!wifiAvailable()) return "";
    return runOut("iwctl",{"station","wlan0","show"},700);
}
static void notify(const QString &title, const QString &body){
    QProcess::startDetached("/bin/sh", {"-c",
        QString("ishu-shell notify '%1' '%2' >/dev/null 2>&1")
        .arg(QString(title).replace("'",""), QString(body).replace("'",""))});
}

// ---------- theme ----------
struct Pal { QColor fg, mut, acc; bool dark; };
static Pal pal(){ bool d=darkMode(); return {d?QColor(245,245,247):QColor(28,28,34),
    d?QColor(168,168,179):QColor(92,92,102), QColor(10,132,255), d}; }
static QString styleSheet(){
    Pal p=pal();
    QString fg=p.dark?"#f5f5f7":"#1c1c22", mut=p.dark?"#a8a8b3":"#5c5c66";
    QString card=p.dark?"rgba(255,255,255,16)":"rgba(255,255,255,150)";
    QString cardH=p.dark?"rgba(255,255,255,30)":"rgba(255,255,255,210)";
    QString field=p.dark?"rgba(255,255,255,20)":"rgba(0,0,0,14)";
    QString win=p.dark?"rgba(30,30,40,238)":"rgba(246,246,250,242)";
    return QString(
      "*{font-family:'Inter','DejaVu Sans',sans-serif;font-size:13px;color:%1;}"
      "QWidget{background:transparent;}"
      "QWidget#window{background:%6;}"
      "QLabel{background:transparent;} QLabel#muted{color:%2;background:transparent;}"
      "QLabel#title{font-size:19px;font-weight:700;background:transparent;}"
      "QLabel#bigtitle{font-size:27px;font-weight:800;background:transparent;}"
      "QWidget#card{background:%3;border:1px solid %7;border-radius:18px;}"
      "QWidget#card:hover{background:%4;}"
      "QPushButton{background:%3;border:1px solid %7;border-radius:12px;padding:7px 14px;}"
      "QPushButton:hover{background:%4;} QPushButton:pressed{background:rgba(10,132,255,90);}"
      "QPushButton:disabled{color:%2;}"
      "QPushButton#primary{background:#0a84ff;color:white;font-weight:600;border:none;}"
      "QPushButton#primary:hover{background:#3395ff;}"
      "QPushButton#danger{background:rgba(255,69,58,200);color:white;font-weight:600;border:none;}"
      "QPushButton#side{text-align:left;padding:9px 12px;border-radius:11px;background:transparent;border:none;}"
      "QPushButton#side:hover{background:%3;}"
      "QPushButton#side[sel=true]{background:#0a84ff;color:white;font-weight:600;}"
      "QPushButton#barbtn{background:transparent;padding:3px 9px;border-radius:8px;border:none;font-weight:600;}"
      "QPushButton#barbtn:hover{background:%3;}"
      "QPushButton#tile{background:%3;border:1px solid %7;border-radius:16px;padding:12px;}"
      "QPushButton#tile:hover{background:%4;}"
      "QLineEdit{background:%5;border:1px solid %7;border-radius:13px;padding:9px 14px;selection-background-color:#0a84ff;}"
      "QLineEdit:focus{border:1px solid rgba(10,132,255,180);}"
      "QListWidget{background:transparent;border:none;outline:none;}"
      "QListWidget::item{padding:8px 10px;border-radius:11px;background:transparent;}"
      "QListWidget::item:hover{background:%3;}"
      "QListWidget::item:selected{background:#0a84ff;color:white;}"
      "QTableWidget{background:transparent;border:none;gridline-color:transparent;outline:none;}"
      "QTableWidget::item{padding:5px 8px;border:none;background:transparent;}"
      "QTableWidget::item:selected{background:rgba(10,132,255,160);color:white;border-radius:8px;}"
      "QHeaderView::section{background:transparent;color:%2;border:none;padding:6px 8px;font-weight:600;}"
      "QScrollArea{border:none;background:transparent;}"
      "QScrollArea>QWidget>QWidget{background:transparent;}"
      "QScrollBar:vertical{background:transparent;width:9px;margin:2px;}"
      "QScrollBar::handle:vertical{background:%8;border-radius:4px;min-height:36px;}"
      "QScrollBar::handle:vertical:hover{background:rgba(10,132,255,170);}"
      "QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}"
      "QScrollBar:horizontal{background:transparent;height:9px;margin:2px;}"
      "QScrollBar::handle:horizontal{background:%8;border-radius:4px;min-width:36px;}"
      "QScrollBar::add-line:horizontal,QScrollBar::sub-line:horizontal{width:0;}"
      "QSlider::groove:horizontal{height:6px;border-radius:3px;background:%5;}"
      "QSlider::sub-page:horizontal{height:6px;border-radius:3px;background:#0a84ff;}"
      "QSlider::handle:horizontal{width:18px;height:18px;margin:-6px 0;border-radius:9px;background:white;border:1px solid rgba(0,0,0,40);}"
      "QTextEdit{background:%5;border:none;border-radius:14px;padding:10px;}"
      "QComboBox{background:%5;border:1px solid %7;border-radius:12px;padding:8px 12px;}"
      "QComboBox QAbstractItemView{background:%6;border-radius:12px;selection-background-color:#0a84ff;}"
      "QMenu{background:%6;border:1px solid %7;border-radius:14px;padding:6px;}"
      "QMenu::item{padding:7px 22px 7px 12px;border-radius:9px;background:transparent;}"
      "QMenu::item:selected{background:#0a84ff;color:white;}"
      "QToolTip{background:%6;color:%1;border:1px solid %7;border-radius:10px;padding:6px 10px;}"
    ).arg(fg,mut,card,cardH,field,win,
          p.dark?"rgba(255,255,255,26)":"rgba(0,0,0,18)",
          p.dark?"rgba(255,255,255,55)":"rgba(0,0,0,60)");
}
static void applyStyle(QWidget *w){ w->setStyleSheet(styleSheet()); }

// liquid-glass panel painting
static void paintGlass(QPainter &p, const QRectF &r, qreal radius, bool strong=false){
    Pal pl=pal();
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath path; path.addRoundedRect(r, radius, radius);
    QLinearGradient g(r.topLeft(), r.bottomLeft());
    if(pl.dark){
        g.setColorAt(0, QColor(58,58,74, strong?225:185));
        g.setColorAt(0.5, QColor(34,34,46, strong?225:175));
        g.setColorAt(1, QColor(24,24,34, strong?230:185));
    } else {
        g.setColorAt(0, QColor(255,255,255, strong?235:205));
        g.setColorAt(0.5, QColor(248,248,252, strong?235:195));
        g.setColorAt(1, QColor(236,238,246, strong?240:205));
    }
    p.fillPath(path, g);
    // top specular highlight
    QPainterPath hl; hl.addRoundedRect(r.adjusted(1,1,-1,-r.height()*0.55), radius, radius);
    QLinearGradient hg(r.topLeft(), QPointF(r.left(), r.top()+r.height()*0.45));
    hg.setColorAt(0, QColor(255,255,255, pl.dark?42:90));
    hg.setColorAt(1, QColor(255,255,255,0));
    p.save(); p.setClipPath(path); p.fillPath(hl, hg); p.restore();
    p.setPen(QPen(pl.dark?QColor(255,255,255,52):QColor(255,255,255,190), 1));
    p.setBrush(Qt::NoBrush); p.drawPath(path);
    p.setPen(QPen(pl.dark?QColor(0,0,0,70):QColor(0,0,0,26), 1));
    QPainterPath outer; outer.addRoundedRect(r.adjusted(-0.5,-0.5,0.5,0.5), radius+0.5, radius+0.5);
    p.drawPath(outer);
}

// ---------- animations ----------
static void animateIn(QWidget *w, int dy=14, int ms=260){
    if(!animOn()) return;
    QRect end=w->geometry();
    w->setWindowOpacity(0.0);
    w->move(end.x(), end.y()+dy);
    auto *grp=new QParallelAnimationGroup(w);
    auto *a1=new QPropertyAnimation(w,"windowOpacity",grp);
    a1->setDuration(ms); a1->setStartValue(0.0); a1->setEndValue(1.0);
    a1->setEasingCurve(QEasingCurve::OutCubic);
    auto *a2=new QPropertyAnimation(w,"geometry",grp);
    a2->setDuration(ms); a2->setStartValue(QRect(end.x(),end.y()+dy,end.width(),end.height()));
    a2->setEndValue(end); a2->setEasingCurve(QEasingCurve::OutBack);
    grp->start(QAbstractAnimation::DeleteWhenStopped);
}
static void animatePop(QWidget *w, int ms=240){ // scale from 94% + fade
    if(!animOn()) return;
    QRect end=w->geometry();
    int dw=int(end.width()*0.06), dh=int(end.height()*0.06);
    QRect start(end.x()+dw/2, end.y()+dh/2, end.width()-dw, end.height()-dh);
    w->setGeometry(start); w->setWindowOpacity(0.0);
    auto *grp=new QParallelAnimationGroup(w);
    auto *a1=new QPropertyAnimation(w,"windowOpacity",grp);
    a1->setDuration(ms); a1->setStartValue(0.0); a1->setEndValue(1.0);
    a1->setEasingCurve(QEasingCurve::OutCubic);
    auto *a2=new QPropertyAnimation(w,"geometry",grp);
    a2->setDuration(ms); a2->setStartValue(start); a2->setEndValue(end);
    a2->setEasingCurve(QEasingCurve::OutBack);
    grp->start(QAbstractAnimation::DeleteWhenStopped);
}
static void animateOutClose(QWidget *w, int ms=170){
    if(!animOn()){ w->close(); return; }
    auto *a=new QPropertyAnimation(w,"windowOpacity",w);
    a->setDuration(ms); a->setStartValue(w->windowOpacity()); a->setEndValue(0.0);
    a->setEasingCurve(QEasingCurve::InCubic);
    QObject::connect(a,&QPropertyAnimation::finished,w,[w]{ w->close(); });
    a->start(QAbstractAnimation::DeleteWhenStopped);
}
static void placeWindow(QWidget *w){
    auto scr=QApplication::primaryScreen()->geometry();
    int x=qMax(8,(scr.width()-w->width())/2);
    int y=qMax(74,(scr.height()-104-w->height())/2+40);
    w->move(x,y);
}
static void fadeContent(QWidget *w){
    if(!animOn()) return;
    auto *eff=new QGraphicsOpacityEffect(w); w->setGraphicsEffect(eff);
    QPointer<QGraphicsOpacityEffect> guard(eff);
    auto *a=new QPropertyAnimation(eff,"opacity",w);
    a->setDuration(220); a->setStartValue(0.25); a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(a,&QPropertyAnimation::finished,w,[w,guard]{
        if(guard && w->graphicsEffect()==guard.data()) w->setGraphicsEffect(nullptr);
    });
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

// ---------- apps ----------
struct App { QString name, exec, icon, match; };
static QList<App> pinnedApps(){
    return {
      {"Ishu Files","ishu-shell files","/usr/share/ishu/icons/files.png","ishu-shell files"},
      {"Ishu Apps","ishu-shell apps","/usr/share/ishu/icons/apps.png","ishu-shell apps"},
      {"Ishu Store","ishu-shell store","/usr/share/ishu/icons/store.png","ishu-shell store"},
      {"Ishu Notes","ishu-shell notes","/usr/share/ishu/icons/notes.png","ishu-shell notes"},
      {"Ishu Terminal","qterminal","/usr/share/ishu/icons/terminal.png","qterminal"},
      {"Ishu Settings","ishu-shell settings","/usr/share/ishu/icons/settings.png","ishu-shell settings"},
    };
}
static QList<App> desktopApps(){
    QList<App> out; QDir d("/usr/share/applications");
    for(auto &fn : d.entryList({"*.desktop"}, QDir::Files)){
        QFile f(d.filePath(fn)); if(!f.open(QIODevice::ReadOnly)) continue;
        QString name,exec,icon; bool nodisp=false, inEntry=false;
        for(auto &line : QString::fromUtf8(f.readAll()).split('\n')){
            if(line.startsWith('[')) inEntry=(line.trimmed()=="[Desktop Entry]");
            if(!inEntry) continue;
            if(line.startsWith("Name=")&&name.isEmpty()) name=line.mid(5).trimmed();
            else if(line.startsWith("Exec=")) exec=line.mid(5).trimmed();
            else if(line.startsWith("Icon=")) icon=line.mid(5).trimmed();
            else if(line.startsWith("NoDisplay=true")) nodisp=true;
        }
        if(!nodisp && !name.isEmpty() && !exec.isEmpty())
            out.append({name,exec,icon,exec.split(' ').first()});
    }
    std::sort(out.begin(),out.end(),[](const App&a,const App&b){return a.name.toLower()<b.name.toLower();});
    return out;
}
static QPixmap iconPixmap(const QString &icon, int sz){
    if(icon.startsWith('/') && QFile::exists(icon)) return QIcon(icon).pixmap(sz,sz);
    QIcon ic=QIcon::fromTheme(icon);
    if(!ic.isNull()) return ic.pixmap(sz,sz);
    return QIcon("/usr/share/ishu/icons/apps.png").pixmap(sz,sz);
}
static bool procRunning(const QString &match){
    QDir proc("/proc");
    for(auto &e : proc.entryList(QDir::Dirs|QDir::NoDotAndDotDot)){
        bool ok; e.toInt(&ok); if(!ok) continue;
        if(e.toInt()==(int)getpid()) continue;
        QFile f("/proc/"+e+"/cmdline"); if(!f.open(QIODevice::ReadOnly)) continue;
        QString c=QString::fromUtf8(f.readAll()).replace('\0',' ');
        if(c.contains(match) && !c.contains("ishu-shell desktop") &&
           !c.contains("ishu-shell dock") && !c.contains("ishu-shell bar")) return true;
    }
    return false;
}

// ---------- X11 window management ----------
static Display* xDisplay(){ static Display *d=XOpenDisplay(nullptr); return d; }
static Atom xAtom(const char *n){ return XInternAtom(xDisplay(), n, False); }
static void setWindowType(QWidget *w, const char *type){
    Display *d=xDisplay(); if(!d) return;
    Atom t=xAtom(type);
    XChangeProperty(d,(Window)w->winId(),xAtom("_NET_WM_WINDOW_TYPE"),XA_ATOM,32,
                    PropModeReplace,(unsigned char*)&t,1);
    XFlush(d);
}
static void setStrut(QWidget *w, bool top, int h){
    Display *d=xDisplay(); if(!d) return;
    long vals[12]={0};
    int sw=QApplication::primaryScreen()->geometry().width();
    if(top){ vals[2]=h; vals[8]=0; vals[9]=sw; } else { vals[3]=h; vals[10]=0; vals[11]=sw; }
    XChangeProperty(d,(Window)w->winId(),xAtom("_NET_WM_STRUT_PARTIAL"),XA_CARDINAL,32,
                    PropModeReplace,(unsigned char*)vals,12);
    XFlush(d);
}
static void sendClientMsg(Window win, const char *type, long a=0,long b=0,long c=0,long e=0,long f=0){
    Display *d=xDisplay(); if(!d) return;
    XEvent ev{}; ev.xclient.type=ClientMessage; ev.xclient.window=win;
    ev.xclient.message_type=xAtom(type); ev.xclient.format=32;
    ev.xclient.data.l[0]=a; ev.xclient.data.l[1]=b; ev.xclient.data.l[2]=c;
    ev.xclient.data.l[3]=e; ev.xclient.data.l[4]=f;
    XSendEvent(d, DefaultRootWindow(d), False,
               SubstructureRedirectMask|SubstructureNotifyMask, &ev);
    XFlush(d);
}
struct WinInfo { Window id; QString title, cls; QRect geo; int desktop; bool minimized, above; };
static QString xPropString(Window w, const char *name){
    Display *d=xDisplay(); if(!d) return "";
    Atom type; int fmt; unsigned long n,after; unsigned char *data=nullptr;
    if(XGetWindowProperty(d,w,xAtom(name),0,512,False,AnyPropertyType,&type,&fmt,&n,&after,&data)==Success && data){
        QString s=QString::fromUtf8((char*)data); XFree(data); return s;
    }
    return "";
}
static long xPropLong(Window w, const char *name, long def=-1){
    Display *d=xDisplay(); if(!d) return def;
    Atom type; int fmt; unsigned long n,after; unsigned char *data=nullptr;
    if(XGetWindowProperty(d,w,xAtom(name),0,4,False,AnyPropertyType,&type,&fmt,&n,&after,&data)==Success && data){
        long v=*(long*)data; XFree(data); return v;
    }
    return def;
}
static QString friendlyName(const QString &title, const QString &cls){
    QString low=(title+" "+cls).toLower();
    if(low.contains("pcmanfm")||low.contains("ishu files")) return "Ishu Files";
    if(low.contains("qterminal")||low.contains("ishu terminal")) return "Ishu Terminal";
    if(low.contains("featherpad")||low.contains("ishu notes")) return "Ishu Notes";
    if(low.contains("ishu store")) return "Ishu Store";
    if(low.contains("ishu settings")) return "Ishu Settings";
    if(low.contains("ishu tasks")) return "Ishu Tasks";
    if(!title.isEmpty() && !title.contains("ishu-shell")) return title.left(42);
    if(!cls.isEmpty()) return cls.left(42);
    return "Ishu Desktop";
}
static QList<WinInfo> windowList(bool allDesktops=true){
    QList<WinInfo> out; Display *d=xDisplay(); if(!d) return out;
    Window root=DefaultRootWindow(d);
    Atom type; int fmt; unsigned long n,after; unsigned char *data=nullptr;
    if(XGetWindowProperty(d,root,xAtom("_NET_CLIENT_LIST"),0,1024,False,XA_WINDOW,
                          &type,&fmt,&n,&after,&data)!=Success || !data) return out;
    Window *wins=(Window*)data;
    for(unsigned long i=0;i<n;i++){
        Window w=wins[i];
        QString title=xPropString(w,"_NET_WM_NAME");
        XClassHint hint{}; QString cls;
        if(XGetClassHint(d,w,&hint)){ if(hint.res_class) cls=hint.res_class; }
        // skip shell furniture
        QString low=(title+" "+cls).toLower();
        if(title=="Ishu Bar"||title=="Ishu Dock"||title=="Ishu Wallpaper") continue;
        XWindowAttributes at{};
        if(!XGetWindowAttributes(d,w,&at)) continue;
        if(at.map_state==IsUnmapped && xPropLong(w,"_NET_WM_DESKTOP")<0) { /* minimized still listed */ }
        int desk=(int)xPropLong(w,"_NET_WM_DESKTOP",0);
        // state atoms
        bool mini=false, above=false;
        Atom t2; int f2; unsigned long n2,a2; unsigned char *d2=nullptr;
        if(XGetWindowProperty(d,w,xAtom("_NET_WM_STATE"),0,64,False,XA_ATOM,&t2,&f2,&n2,&a2,&d2)==Success && d2){
            Atom *atoms=(Atom*)d2;
            for(unsigned long k=0;k<n2;k++){
                if(atoms[k]==xAtom("_NET_WM_STATE_HIDDEN")) mini=true;
                if(atoms[k]==xAtom("_NET_WM_STATE_ABOVE")) above=true;
            }
            XFree(d2);
        }
        if(low.contains("ishu search")||low.contains("ishu apps")) continue;
        out.append({w, friendlyName(title,cls), cls,
                    QRect(at.x,at.y,at.width,at.height), desk, mini, above});
    }
    XFree(data);
    (void)allDesktops;
    return out;
}
static Window activeWindowId(){
    Display *d=xDisplay(); if(!d) return 0;
    return (Window)xPropLong(DefaultRootWindow(d),"_NET_ACTIVE_WINDOW",0);
}
static int currentDesktop(){
    Display *d=xDisplay(); if(!d) return 0;
    return (int)xPropLong(DefaultRootWindow(d),"_NET_CURRENT_DESKTOP",0);
}
static void activateXWindow(Window w){
    Display *d=xDisplay(); if(!d) return;
    int desk=(int)xPropLong(w,"_NET_WM_DESKTOP",-1);
    if(desk>=0 && desk!=currentDesktop())
        sendClientMsg(DefaultRootWindow(d),"_NET_CURRENT_DESKTOP",desk,CurrentTime);
    XMapRaised(d,w);
    sendClientMsg(w,"_NET_ACTIVE_WINDOW",1,CurrentTime);
    XSetInputFocus(d,w,RevertToParent,CurrentTime);
    XFlush(d);
}
static QString activeAppName(){
    Window w=activeWindowId(); if(!w) return "Ishu Desktop";
    QString title=xPropString(w,"_NET_WM_NAME");
    XClassHint hint{}; QString cls;
    if(XGetClassHint(xDisplay(),w,&hint) && hint.res_class) cls=hint.res_class;
    QString n=friendlyName(title,cls);
    if(n.contains("penbox")||n=="Ishu Bar"||n=="Ishu Dock"||n=="Ishu Wallpaper"||
       n=="Ishu Overview"||n=="Ishu Search"||n=="Ishu Apps"||n=="Ishu Switcher")
        return "Ishu Desktop";
    return n;
}
static volatile sig_atomic_t reloadFlag=0;
static void onUsr1(int){ reloadFlag=1; }

// ---------- Wallpaper (crossfade) ----------
class Wallpaper : public QWidget {
public:
    Wallpaper(){
        setWindowTitle("Ishu Wallpaper");
        setWindowFlags(Qt::FramelessWindowHint|Qt::WindowStaysOnBottomHint);
        setAttribute(Qt::WA_X11NetWmWindowTypeDesktop);
        setGeometry(QApplication::primaryScreen()->geometry());
        cur.load(wallpaperPath());
        show(); setWindowType(this,"_NET_WM_WINDOW_TYPE_DESKTOP");
        auto *t=new QTimer(this);
        connect(t,&QTimer::timeout,this,[this]{ if(reloadFlag){ reloadFlag=0; crossfade(); } });
        t->start(600);
    }
    void crossfade(){
        QPixmap np; np.load(wallpaperPath());
        if(np.isNull() || np.cacheKey()==cur.cacheKey()){ update(); return; }
        prev=cur; cur=np; fade=0;
        if(!animOn()){ prev=QPixmap(); update(); return; }
        auto *t=new QTimer(this);
        connect(t,&QTimer::timeout,this,[this,t]{
            fade+=0.06; update();
            if(fade>=1){ prev=QPixmap(); t->stop(); t->deleteLater(); }
        });
        t->start(16);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        auto draw=[&](const QPixmap &pm, qreal op){
            if(pm.isNull()) return;
            p.setOpacity(op);
            p.drawPixmap(rect(), pm.scaled(size(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation));
        };
        if(!prev.isNull()){ draw(prev,1); draw(cur,qMin(1.0,fade)); }
        else draw(cur,1);
        if(cur.isNull()) p.fillRect(rect(), darkMode()?QColor(18,20,38):QColor(218,228,246));
    }
private: QPixmap cur, prev; qreal fade=1;
};

// ---------- Dock (smooth magnification, tooltip, bounce) ----------
class Dock : public QWidget {
public:
    Dock(){
        setWindowTitle("Ishu Dock");
        setWindowFlags(Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::Tool);
        setAttribute(Qt::WA_TranslucentBackground);
        setMouseTracking(true);
        apps=pinnedApps();
        scales.fill(1.0, apps.size()+1);
        targets.fill(1.0, apps.size()+1);
        bounce.fill(0, apps.size()+1);
        int w=apps.size()*64+110;
        resize(w,92);
        auto g=QApplication::primaryScreen()->geometry();
        move((g.width()-width())/2, g.height()-height()-8);
        show(); setWindowType(this,"_NET_WM_WINDOW_TYPE_DOCK"); setStrut(this,false,100);
        refreshRunning();
        auto *t=new QTimer(this);
        connect(t,&QTimer::timeout,this,[this]{ step(); });
        t->start(16);
        tick=0;
        auto *rt=new QTimer(this);
        connect(rt,&QTimer::timeout,this,[this]{ refreshRunning(); update(); });
        rt->start(2500);
        QString hov=qEnvironmentVariable("ISHU_HOVER");
        if(!hov.isEmpty()){ hoverX=hov.toInt(); }
    }
    int slotX(int i) const { return 16+i*64+(i==(int)apps.size()?18:0); }
    void step(){
        bool dirty=false;
        for(int i=0;i<scales.size();i++){
            double tgt=1.0;
            if(hoverX>=0){
                double dist=qAbs(hoverX-(slotX(i)+24));
                tgt=1.0+qMax(0.0,0.55-dist/150.0);
            }
            targets[i]=tgt;
            double ns=scales[i]+(tgt-scales[i])*0.22;
            if(qAbs(ns-scales[i])>0.002){ scales[i]=ns; dirty=true; }
            if(bounce[i]>0){ bounce[i]-=0.045; dirty=true; }
        }
        if(dirty) update();
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        QRectF pill(4,26,width()-8,62);
        // soft shadow
        p.setBrush(QColor(0,0,0,70)); p.setPen(Qt::NoPen);
        p.drawRoundedRect(pill.adjusted(0,3,0,5),24,24);
        paintGlass(p,pill,24);
        Pal pl=pal();
        for(int i=0;i<=apps.size();i++){
            bool trash=(i==apps.size());
            QString icon=trash?"/usr/share/ishu/icons/trash.png":apps[i].icon;
            int sz=int(48*scales[i]);
            int cx=slotX(i)+24;
            int by=0;
            if(bounce[i]>0) by=int(qAbs(qSin(bounce[i]*3.14159))*16);
            int x=cx-sz/2, y=height()-16-sz-by;
            p.drawPixmap(x,y,iconPixmap(icon,sz));
            bool run=trash? false : (i<running.size() && running[i]);
            if(run){
                p.setBrush(pl.dark?QColor(255,255,255,235):QColor(40,40,50,235));
                p.setPen(Qt::NoPen); p.drawEllipse(cx-3,height()-11,6,6);
            }
            if(i==apps.size()-1){
                p.setPen(QColor(255,255,255,pl.dark?60:110));
                p.drawLine(slotX(i)+56,38,slotX(i)+56,height()-22);
            }
        }
        // tooltip
        if(hoverIdx>=0){
            QString name=hoverIdx==apps.size()?"Trash":apps[hoverIdx].name;
            QFont f("Inter"); f.setPixelSize(12); f.setWeight(QFont::DemiBold); p.setFont(f);
            int tw=p.fontMetrics().horizontalAdvance(name)+22;
            int cx=slotX(hoverIdx)+24;
            QRectF tip(qBound(2,cx-tw/2,width()-tw-2),0,tw,24);
            paintGlass(p,tip,12,true);
            p.setPen(pl.fg);
            p.drawText(tip,Qt::AlignCenter,name);
        }
    }
    int idxAt(int x) const {
        for(int i=0;i<=apps.size();i++)
            if(x>=slotX(i)-6 && x<slotX(i)+58) return i;
        return -1;
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        hoverX=e->position().x(); hoverIdx=idxAt(hoverX); update();
    }
    void leaveEvent(QEvent*) override { hoverX=-1; hoverIdx=-1; update(); }
    void mousePressEvent(QMouseEvent *e) override {
        int idx=idxAt(int(e->position().x()));
        if(idx<0) return;
        if(e->button()==Qt::RightButton){ contextMenu(idx,e->globalPosition().toPoint()); return; }
        bounce[idx]=1.0; playSound("pop");
        if(idx==apps.size()) launch("ishu-shell files trash");
        else launch(apps[idx].exec);
    }
    void contextMenu(int idx, QPoint pos){
        QMenu m; applyStyle(&m);
        QString name=idx==apps.size()?"Trash":apps[idx].name;
        QAction *open=m.addAction("Open "+name);
        QAction *quit=nullptr;
        if(idx<apps.size() && idx<running.size() && running[idx])
            quit=m.addAction("Quit "+name);
        QAction *sel=m.exec(pos);
        if(sel==open){ bounce[idx]=1.0; launch(idx==apps.size()?"ishu-shell files trash":apps[idx].exec); }
        else if(quit && sel==quit)
            QProcess::execute("pkill",{"-f",apps[idx].match});
        refreshRunning(); update();
    }
    void refreshRunning(){ running.clear(); for(auto &a:apps) running.append(procRunning(a.match)); }
private:
    QList<App> apps; QList<bool> running;
    QVector<double> scales, targets, bounce;
    int hoverX=-1, hoverIdx=-1, tick;
};

// ---------- Toast notifications ----------
class Toast : public QWidget {
public:
    Toast(const QString &title, const QString &body){
        setWindowFlags(Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::Tool);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_DeleteOnClose);
        resize(340, body.isEmpty()?64:84);
        auto g=QApplication::primaryScreen()->geometry();
        move(g.width()-width()-16, 44);
        auto *l=new QHBoxLayout(this); l->setContentsMargins(16,12,16,12); l->setSpacing(12);
        auto *ic=new QLabel(); ic->setPixmap(iconPixmap("/usr/share/ishu/icons/logo.png",34));
        l->addWidget(ic);
        auto *col=new QVBoxLayout(); col->setSpacing(2);
        auto *t=new QLabel(title); t->setStyleSheet("font-weight:700;background:transparent;");
        col->addWidget(t);
        if(!body.isEmpty()){
            auto *b=new QLabel(body); b->setObjectName("muted"); b->setWordWrap(true);
            col->addWidget(b);
        }
        l->addLayout(col); l->addStretch();
        auto *x=new QPushButton("✕"); x->setObjectName("barbtn");
        connect(x,&QPushButton::clicked,this,[this]{ animateOutClose(this); });
        l->addWidget(x);
        applyStyle(this); show(); animateIn(this,-16,300);
        QTimer::singleShot(5200,this,[this]{ animateOutClose(this,260); });
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setBrush(QColor(0,0,0,60)); p.setPen(Qt::NoPen);
        p.drawRoundedRect(rect().adjusted(2,4,-2,-1),18,18);
        paintGlass(p,rect().adjusted(1,1,-1,-3),18,true);
    }
    void mousePressEvent(QMouseEvent*) override { animateOutClose(this); }
};

// glass panel widget used by popups/overlays
class GlassPanel : public QWidget {
public:
    GlassPanel(QWidget *parent=nullptr): QWidget(parent){
        setAttribute(Qt::WA_TranslucentBackground);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setBrush(QColor(0,0,0,64)); p.setPen(Qt::NoPen);
        p.drawRoundedRect(rect().adjusted(2,5,-2,-1),20,20);
        paintGlass(p,rect().adjusted(1,1,-1,-4),20,true);
    }
};

// ---------- Bar + menus + Control Center ----------
class Bar : public QWidget {
public:
    Bar(){
        setWindowTitle("Ishu Bar");
        setWindowFlags(Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::Tool);
        setAttribute(Qt::WA_TranslucentBackground);
        auto g=QApplication::primaryScreen()->geometry();
        setGeometry(0,0,g.width(),36);   // flush to top edge, full width
        auto *lay=new QHBoxLayout(this);
        lay->setContentsMargins(12,2,12,2); lay->setSpacing(6);
        auto *logo=new QPushButton(); logo->setObjectName("barbtn");
        logo->setIcon(QIcon("/usr/share/ishu/icons/logo.png")); logo->setIconSize({22,22}); logo->setFixedSize(36,30);
        logo->setToolTip("Ishu OS");
        connect(logo,&QPushButton::clicked,this,[this,logo]{ togglePopup(logo,"menu"); });
        appLbl=new QLabel("Ishu Desktop");
        appLbl->setStyleSheet("font-weight:700;background:transparent;padding:0 6px;");
        lay->addWidget(logo); lay->addWidget(appLbl);
        // workspace pills
        lay->addSpacing(10);
        for(int i=0;i<4;i++){
            auto *b=new QPushButton(QString::number(i+1));
            b->setObjectName("barbtn"); b->setFixedSize(30,26);
            b->setToolTip("Desktop "+QString::number(i+1));
            connect(b,&QPushButton::clicked,this,[i]{
                sendClientMsg(DefaultRootWindow(xDisplay()),"_NET_CURRENT_DESKTOP",i,CurrentTime);
            });
            wsBtns.append(b); lay->addWidget(b);
        }
        lay->addStretch();
        statusLbl=new QLabel(); statusLbl->setStyleSheet("background:transparent;font-weight:600;");
        lay->addWidget(statusLbl);
        auto *ov=new QPushButton("▦"); ov->setFixedSize(38,30); ov->setStyleSheet("font-size:17px;"); ov->setObjectName("barbtn"); ov->setToolTip("Overview");
        connect(ov,&QPushButton::clicked,this,[]{ launch("ishu-shell overview"); });
        auto *cc=new QPushButton("◐"); cc->setFixedSize(38,30); cc->setStyleSheet("font-size:17px;"); cc->setObjectName("barbtn"); cc->setToolTip("Control Center");
        connect(cc,&QPushButton::clicked,this,[this,cc]{ togglePopup(cc,"control"); });
        auto *search=new QPushButton("⌕"); search->setFixedSize(38,30); search->setStyleSheet("font-size:17px;"); search->setObjectName("barbtn"); search->setToolTip("Ishu Search");
        connect(search,&QPushButton::clicked,this,[]{ launch("ishu-shell search"); });
        clockLbl=new QLabel(); clockLbl->setStyleSheet("font-weight:600;background:transparent;padding:0 4px;");
        lay->addWidget(ov); lay->addWidget(cc); lay->addWidget(search); lay->addWidget(clockLbl);
        applyStyle(this); show();
        setWindowType(this,"_NET_WM_WINDOW_TYPE_DOCK"); setStrut(this,true,36);
        auto *t=new QTimer(this); connect(t,&QTimer::timeout,this,[this]{ tick(); });
        t->start(1000); tick();
        // clipboard history monitor
        connect(QApplication::clipboard(),&QClipboard::dataChanged,this,[this]{ saveClip(); });
        QString demo=qEnvironmentVariable("ISHU_DEMO");
        if(demo=="control") QTimer::singleShot(700,this,[this,cc]{ togglePopup(cc,"control"); });
        if(demo=="menu") QTimer::singleShot(700,this,[this,logo]{ togglePopup(logo,"menu"); });
    }
    void saveClip(){
        QString txt=QApplication::clipboard()->text().trimmed();
        if(txt.isEmpty() || txt.size()>4000) return;
        QString path=homeDir()+"/.cache/ishu/clipboard.txt";
        QDir().mkpath(homeDir()+"/.cache/ishu");
        QStringList items;
        QFile f(path);
        if(f.open(QIODevice::ReadOnly))
            items=QString::fromUtf8(f.readAll()).split("\n---ISHU---\n",Qt::SkipEmptyParts);
        items.removeAll(txt); items.prepend(txt);
        while(items.size()>20) items.removeLast();
        QFile o(path);
        if(o.open(QIODevice::WriteOnly)) o.write(items.join("\n---ISHU---\n").toUtf8());
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        Pal pl=pal();
        QLinearGradient g(0,0,0,height());
        if(pl.dark){ g.setColorAt(0,QColor(52,52,68,178)); g.setColorAt(1,QColor(28,28,40,168)); }
        else { g.setColorAt(0,QColor(255,255,255,205)); g.setColorAt(1,QColor(240,242,250,190)); }
        p.fillRect(rect(),g);
        p.setPen(QColor(255,255,255,pl.dark?46:170));
        p.drawLine(0,0,width(),0);
        p.setPen(pl.dark?QColor(0,0,0,90):QColor(0,0,0,36));
        p.drawLine(0,height()-1,width(),height()-1);
    }
    int tickN=0;
    void tick(){
        if(reloadFlag){ /* wallpaper handles its own; bar restyles */ applyStyle(this); update(); }
        clockLbl->setText(QDateTime::currentDateTime().toString("ddd d MMM  HH:mm"));
        appLbl->setText(activeAppName());
        int cd=currentDesktop();
        for(int i=0;i<wsBtns.size();i++)
            wsBtns[i]->setStyleSheet(i==cd
                ? "background:#0a84ff;color:white;border-radius:8px;padding:3px 0;font-weight:700;border:none;"
                : "");
        if(tickN++%8!=0) return;
        QString s;
        QString iw=wifiShow();
        if(iw.contains("connected")) s+="Wi-Fi   ";
        QDir ps("/sys/class/power_supply");
        for(auto &e: ps.entryList(QDir::Dirs|QDir::NoDotAndDotDot)){
            QFile f(ps.filePath(e+"/capacity"));
            if(f.open(QIODevice::ReadOnly)){ s+=QString(f.readAll()).trimmed()+"%"; break; }
        }
        statusLbl->setText(s);
    }
    QWidget* makePopup(QPushButton *anchor, int w, int h, bool rightAlign){
        auto *pop=new QWidget(nullptr, Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::Tool);
        pop->setAttribute(Qt::WA_TranslucentBackground);
        pop->setAttribute(Qt::WA_DeleteOnClose);
        pop->resize(w,h);
        auto scr=QApplication::primaryScreen()->geometry();
        QPoint pos=anchor->mapToGlobal(QPoint(0,anchor->height()+8));
        if(rightAlign) pos.setX(anchor->mapToGlobal(QPoint(anchor->width(),0)).x()-w);
        pos.setX(qBound(8,pos.x(),scr.width()-w-8));
        pop->move(pos);
        auto *outer=new QVBoxLayout(pop); outer->setContentsMargins(0,0,0,0);
        auto *panel=new GlassPanel();
        outer->addWidget(panel);
        applyStyle(pop);
        pop->show(); pop->activateWindow();
        animatePop(pop,230);
        openPop=pop;
        // close when focus leaves
        auto *chk=new QTimer(pop);
        connect(chk,&QTimer::timeout,pop,[this,pop]{
            if(qEnvironmentVariable("ISHU_DEMO").isEmpty() &&
               QApplication::activeWindow()!=pop && !pop->isActiveWindow())
                closePopup();
        });
        chk->start(400);
        return panel;
    }
    void closePopup(){
        if(openPop){ QWidget *p=openPop; openPop=nullptr; openKind=""; animateOutClose(p,150); }
    }
    void togglePopup(QPushButton *anchor, const QString &kind){
        if(openPop && openKind==kind){ closePopup(); return; }
        if(openPop){ openPop->close(); openPop=nullptr; }
        openKind=kind;
        if(kind=="menu") showMenu(anchor); else showControl(anchor);
    }
    void showMenu(QPushButton *anchor){
        auto *panel=makePopup(anchor,248,384,false);
        auto *lay=new QVBoxLayout(panel); lay->setContentsMargins(16,16,16,14); lay->setSpacing(3);
        auto *head=new QHBoxLayout();
        auto *ic=new QLabel(); ic->setPixmap(iconPixmap("/usr/share/ishu/icons/logo.png",30));
        head->addWidget(ic);
        auto *t=new QLabel("Ishu OS"); t->setObjectName("title"); head->addWidget(t);
        head->addStretch(); lay->addLayout(head);
        lay->addSpacing(6);
        struct Item{QString n,c;};
        QList<Item> items={{"About Ishu OS","ishu-shell about"},{"Ishu Settings","ishu-shell settings"},
          {"Ishu Store","ishu-shell store"},{"Ishu Tasks","ishu-shell tasks"},
          {"Keyboard Shortcuts","ishu-shell shortcuts"},{"Screenshot","ishu-shell shot"},
          {"Lock","ishu-shell lock"},{"Sleep","systemctl suspend"},
          {"Restart","systemctl reboot"},{"Shut Down","systemctl poweroff"}};
        for(auto &it: items){
            auto *b=new QPushButton(it.n); b->setObjectName("side");
            connect(b,&QPushButton::clicked,this,[this,it]{ closePopup(); launch(it.c); });
            lay->addWidget(b);
        }
        lay->addStretch();
    }
    QPushButton* toggleTile(const QString &label, bool on, std::function<void(bool)> fn){
        auto *b=new QPushButton();
        b->setCheckable(true); b->setChecked(on);
        b->setFixedHeight(62);
        auto paint=[b,label](bool state){
            b->setText((state?"●  ":"○  ")+label+"\n"+(state?"On":"Off"));
            b->setStyleSheet(state
              ? "background:#0a84ff;color:white;border:none;border-radius:16px;font-weight:700;text-align:left;padding:10px 14px;"
              : "background:rgba(128,128,140,60);border:none;border-radius:16px;font-weight:600;text-align:left;padding:10px 14px;");
        };
        paint(on);
        connect(b,&QPushButton::toggled,b,[paint,fn](bool s){ paint(s); fn(s); });
        return b;
    }
    void showControl(QPushButton *anchor){
        auto *panel=makePopup(anchor,330,404,true);
        auto *lay=new QVBoxLayout(panel); lay->setContentsMargins(18,16,18,16); lay->setSpacing(10);
        auto *t=new QLabel("Control Center"); t->setObjectName("title"); lay->addWidget(t);
        bool wifiOn=wifiShow().contains("connected");
        auto *grid=new QGridLayout(); grid->setSpacing(10);
        grid->addWidget(toggleTile("Wi-Fi",wifiOn,[](bool on){
            QProcess::execute("iwctl",{"device","wlan0","set-property","Powered",on?"on":"off"});
        }),0,0);
        grid->addWidget(toggleTile("Bluetooth",false,[](bool on){
            launch(on?"sudo -n systemctl start bluetooth":"sudo -n systemctl stop bluetooth");
        }),0,1);
        grid->addWidget(toggleTile("Dark Mode",darkMode(),[](bool on){ setDark(on); }),1,0);
        grid->addWidget(toggleTile("Effects",effectsOn(),[](bool on){
            writeCfg("effects",on?"on":"off");
            if(on) launch("picom --config ~/.config/ishu/picom.conf -b");
            else launch("pkill picom");
        }),1,1);
        lay->addLayout(grid);
        auto sliderRow=[&](const QString &name, int val, std::function<void(int)> fn){
            auto *h=new QHBoxLayout();
            auto *l=new QLabel(name); l->setFixedWidth(86); h->addWidget(l);
            auto *s=new QSlider(Qt::Horizontal); s->setRange(0,100); s->setValue(val);
            connect(s,&QSlider::valueChanged,this,fn);
            h->addWidget(s); lay->addLayout(h);
        };
        sliderRow("Volume",currentVolume(),[](int v){
            QProcess::execute("wpctl",{"set-volume","@DEFAULT_AUDIO_SINK@",QString::number(v)+"%"}); QProcess::execute("amixer",{"-q","sset","Master",QString::number(v)+"%"});
        });
        sliderRow("Brightness",currentBrightness(),[](int v){ setBrightness(v); });
        auto *row=new QHBoxLayout(); row->setSpacing(8);
        struct B{QString n,c;};
        for(auto &it: QList<B>{{"Screenshot","ishu-shell shot"},{"Lock","ishu-shell lock"},
                               {"Settings","ishu-shell settings"}}){
            auto *b=new QPushButton(it.n);
            connect(b,&QPushButton::clicked,this,[this,it]{ closePopup(); launch(it.c); });
            row->addWidget(b);
        }
        lay->addLayout(row);
        lay->addStretch();
    }
    static int currentVolume(){
        QString w=runOut("wpctl",{"get-volume","@DEFAULT_AUDIO_SINK@"},700);
        auto wm=QRegularExpression("Volume:\\s*([0-9.]+)").match(w);
        if(wm.hasMatch()) return int(wm.captured(1).toDouble()*100);
        QString o=runOut("amixer",{"sget","Master"},700);
        auto m=QRegularExpression("\\[(\\d+)%\\]").match(o);
        return m.hasMatch()? m.captured(1).toInt():50;
    }
    static QString backlightDir(){
        QDir d("/sys/class/backlight"); auto e=d.entryList(QDir::Dirs|QDir::NoDotAndDotDot);
        return e.isEmpty()? QString(): d.filePath(e.first());
    }
    static int currentBrightness(){
        QString bd=backlightDir(); if(bd.isEmpty()) return 80;
        QFile a(bd+"/brightness"),b(bd+"/max_brightness");
        if(a.open(QIODevice::ReadOnly)&&b.open(QIODevice::ReadOnly)){
            int cur=QString(a.readAll()).trimmed().toInt(), mx=QString(b.readAll()).trimmed().toInt();
            if(mx>0) return cur*100/mx;
        } return 80;
    }
    static void setBrightness(int v){
        QString bd=backlightDir(); if(bd.isEmpty()) return;
        QFile b(bd+"/max_brightness"); if(!b.open(QIODevice::ReadOnly)) return;
        int mx=QString(b.readAll()).trimmed().toInt();
        launch(QString("sudo -n sh -c 'echo %1 > %2/brightness'").arg(mx*qMax(5,v)/100).arg(bd));
    }
private:
    QLabel *appLbl,*clockLbl,*statusLbl;
    QList<QPushButton*> wsBtns;
    QWidget *openPop=nullptr; QString openKind;
};


// ---------- Store ----------
struct StoreItem{ QString name,desc,pkg,cat; bool flatpak; };
static QList<StoreItem> catalog(){
    return {
     {"Firefox","Fast private web browser","firefox-esr","Browsers",false},
     {"Chromium","Open web browser","chromium","Browsers",false},
     {"Brave","Browser with built-in blocking","com.brave.Browser","Browsers",true},
     {"LibreWolf","Privacy-focused browser","io.gitlab.librewolf-community","Browsers",true},
     {"LibreOffice","Documents sheets and slides","org.libreoffice.LibreOffice","Office",true},
     {"OnlyOffice","Office suite with a clean UI","org.onlyoffice.desktopeditors","Office",true},
     {"Thunderbird","Email and calendar","thunderbird","Office",false},
     {"VLC","Plays almost any media","vlc","Media",false},
     {"mpv","Lightweight media player","mpv","Media",false},
     {"GIMP","Image editing","org.gimp.GIMP","Media",true},
     {"Krita","Digital painting","krita","Media",false},
     {"Audacity","Audio editing","org.audacityteam.Audacity","Media",true},
     {"Steam","Games library","com.valvesoftware.Steam","Gaming",true},
     {"Lutris","Game launcher","net.lutris.Lutris","Gaming",true},
     {"Luanti","Voxel sandbox game","luanti","Gaming",false},
     {"VS Code","Code editor","com.visualstudio.code","Dev Tools",true},
     {"Git","Version control","git","Dev Tools",false},
     {"Build Tools","Compiler and build essentials","build-essential","Dev Tools",false},
     {"Ark","Archive manager","ark","Utilities",false},
     {"Flameshot","Screenshots with markup","flameshot","Utilities",false},
     {"htop","System monitor in terminal","htop","Utilities",false},
     {"Telegram","Messaging","org.telegram.desktop","Utilities",true},
     {"Discord","Chat and communities","com.discordapp.Discord","Utilities",true},
     {"Steam (Native)","Games library, native package","steam-installer","Gaming",false},
     {"Heroic","Epic and GOG games launcher","com.heroicgameslauncher.hgl","Gaming",true},
     {"MangoHud","FPS and performance overlay","mangohud","Gaming",false},
     {"GameMode","Gaming performance boost","gamemode","Gaming",false},
     {"NVIDIA Driver","Proprietary graphics driver","nvidia-driver","Gaming",false},
     {"Firefox (Flatpak)","Fast private web browser","org.mozilla.firefox","Browsers",true},
     {"Tor Browser","Anonymous browsing","org.torproject.torbrowser-launcher","Browsers",true},
     {"Signal","Private messaging","org.signal.Signal","Utilities",true},
     {"WhatsApp","Messaging","io.github.mimbrero.WhatsAppDesktop","Utilities",true},
     {"Zoom","Video meetings","us.zoom.Zoom","Office",true},
     {"Obsidian","Notes and knowledge base","md.obsidian.Obsidian","Office",true},
     {"Joplin","Notes that sync","net.cozic.joplin_desktop","Office",true},
     {"Okular","PDF and document viewer","okular","Office",false},
     {"Calibre","E-book library","calibre","Office",false},
     {"Kdenlive","Video editing","org.kde.kdenlive","Media",true},
     {"OBS Studio","Streaming and recording","com.obsproject.Studio","Media",true},
     {"Shotcut","Video editor","org.shotcut.Shotcut","Media",true},
     {"HandBrake","Video converter","fr.handbrake.ghb","Media",true},
     {"Spotify","Music streaming","com.spotify.Client","Media",true},
     {"Plex","Media server player","tv.plex.PlexDesktop","Media",true},
     {"Blender","3D creation suite","org.blender.Blender","Media",true},
     {"Inkscape","Vector graphics","org.inkscape.Inkscape","Media",true},
     {"Android Studio","Android development","com.google.AndroidStudio","Dev Tools",true},
     {"Python","Python language and tools","python3","Dev Tools",false},
     {"Node.js","JavaScript runtime","nodejs","Dev Tools",false},
     {"Docker","Containers","docker.io","Dev Tools",false},
     {"Postman","API testing","com.getpostman.Postman","Dev Tools",true},
     {"FileZilla","FTP client","filezilla","Utilities",false},
     {"qBittorrent","Torrent client","qbittorrent","Utilities",false},
     {"Bitwarden","Password manager","com.bitwarden.desktop","Utilities",true},
     {"KeePassXC","Password manager","org.keepassxc.KeePassXC","Utilities",true},
     {"Timeshift","System snapshots and restore","timeshift","Utilities",false},
     {"GParted","Partition editor","gparted","Utilities",false},
     {"BleachBit","Clean junk files","bleachbit","Utilities",false},
     {"Printer Support","Printers and scanners","cups","Utilities",false},
     {"KDE Connect","Phone integration","kdeconnect","Utilities",false},
     {"Wine","Run Windows apps","wine","Gaming",false},
     {"RetroArch","Retro gaming","org.libretro.RetroArch","Gaming",true},
     {"Minecraft","Sandbox game launcher","com.mojang.Minecraft","Gaming",true},
    };
}
static QStringList g_dpkgs, g_fpkgs; static bool g_pkgsLoaded=false;
static void loadPkgs(bool force=false){
    if(g_pkgsLoaded && !force) return; g_pkgsLoaded=true;
    g_dpkgs=runOut("dpkg-query",{"-W","-f=${Package}\n"},6000).split('\n');
    if(QFile::exists("/usr/bin/flatpak"))
        g_fpkgs=runOut("flatpak",{"list","--app","--columns=application"},6000).split('\n');
}
static bool pkgInstalled(const StoreItem &it){
    if(!g_pkgsLoaded) return false;
    return it.flatpak? g_fpkgs.contains(it.pkg) : g_dpkgs.contains(it.pkg);
}
static QColor tileColor(const QString &name){
    static QList<QColor> cols={QColor(255,120,60),QColor(10,132,255),QColor(48,209,88),
        QColor(191,90,242),QColor(255,55,95),QColor(90,200,250),QColor(255,204,0),
        QColor(100,210,255),QColor(255,159,10)};
    uint h=qHash(name); return cols[h%cols.size()];
}
static QPixmap letterTile(const QString &name, int sz){
    QPixmap pm(sz,sz); pm.fill(Qt::transparent);
    QPainter p(&pm); p.setRenderHint(QPainter::Antialiasing);
    QColor c=tileColor(name);
    QLinearGradient g(0,0,0,sz);
    g.setColorAt(0,c.lighter(125)); g.setColorAt(1,c.darker(115));
    p.setBrush(g); p.setPen(QPen(QColor(255,255,255,80),1));
    p.drawRoundedRect(QRectF(1,1,sz-2,sz-2),sz*0.28,sz*0.28);
    p.setPen(Qt::white);
    QFont f("Inter"); f.setPixelSize(int(sz*0.46)); f.setWeight(QFont::Bold); p.setFont(f);
    p.drawText(pm.rect(),Qt::AlignCenter,name.left(1).toUpper());
    return pm;
}

class Store : public QWidget {
public:
    Store(){
        setWindowTitle("Ishu Store"); resize(1020,620);
        setAttribute(Qt::WA_TranslucentBackground);
        auto *outer=new QHBoxLayout(this); outer->setContentsMargins(0,0,0,0); outer->setSpacing(0);
        auto *side=new QWidget(); side->setFixedWidth(214);
        side->setObjectName("sidebar");
        auto *sl=new QVBoxLayout(side); sl->setContentsMargins(16,20,16,16); sl->setSpacing(4);
        auto *t=new QLabel("Ishu Store"); t->setObjectName("title"); sl->addWidget(t);
        sl->addSpacing(10);
        QStringList cats={"Discover","Browsers","Office","Media","Gaming","Dev Tools","Utilities","Installed"};
        for(auto &c: cats){
            auto *b=new QPushButton(c); b->setObjectName("side");
            b->setProperty("cat",c);
            connect(b,&QPushButton::clicked,this,[this,c]{ showCat(c); });
            catBtns.append(b); sl->addWidget(b);
        }
        sl->addStretch();
        auto *upd=new QPushButton("Update Everything"); upd->setObjectName("primary");
        connect(upd,&QPushButton::clicked,this,[this]{
            runAction("Updating Ishu OS",
              "sudo apt-get update && sudo apt-get upgrade -y; "
              "command -v flatpak >/dev/null && flatpak update -y --user; true");
        });
        sl->addWidget(upd);
        auto *main=new QWidget();
        auto *ml=new QVBoxLayout(main); ml->setContentsMargins(22,18,22,18); ml->setSpacing(12);
        auto *searchRow=new QHBoxLayout();
        search=new QLineEdit(); search->setPlaceholderText("Search apps");
        search->setClearButtonEnabled(true);
        connect(search,&QLineEdit::textChanged,this,[this](const QString&q){ liveFilter(q); });
        auto *deep=new QPushButton("Search All Packages");
        connect(deep,&QPushButton::clicked,this,[this]{ doSearch(search->text()); });
        searchRow->addWidget(search); searchRow->addWidget(deep);
        ml->addLayout(searchRow);
        heading=new QLabel("Discover"); heading->setObjectName("bigtitle"); ml->addWidget(heading);
        sub=new QLabel("Hand-picked apps for Ishu OS"); sub->setObjectName("muted"); ml->addWidget(sub);
        auto *scroll=new QScrollArea(); scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        gridHost=new QWidget(); grid=new QGridLayout(gridHost);
        grid->setSpacing(14); grid->setContentsMargins(2,2,8,2);
        scroll->setWidget(gridHost); ml->addWidget(scroll);
        outer->addWidget(side); outer->addWidget(main);
        applyStyle(this);
        showCat("Discover"); placeWindow(this); placeWindow(this); show(); animateIn(this,18,300);
        QTimer::singleShot(400,this,[this]{ loadPkgs(); showCat(curCat); });
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        paintGlass(p,rect().adjusted(0,0,-1,-1),0,true);
        // sidebar tint
        p.fillRect(QRect(0,0,214,height()),
                   darkMode()?QColor(255,255,255,14):QColor(0,0,0,10));
        p.setPen(darkMode()?QColor(255,255,255,30):QColor(0,0,0,22));
        p.drawLine(214,0,214,height());
    }
    void clearGrid(){
        QLayoutItem *i;
        while((i=grid->takeAt(0))){ if(i->widget()) i->widget()->deleteLater(); delete i; }
    }
    QWidget* card(const StoreItem &it){
        auto *w=new QWidget(); w->setObjectName("card"); w->setFixedSize(228,176);
        auto *l=new QVBoxLayout(w); l->setContentsMargins(16,14,16,14); l->setSpacing(6);
        auto *top=new QHBoxLayout();
        auto *ic=new QLabel(); ic->setPixmap(letterTile(it.name,46)); top->addWidget(ic);
        top->addStretch();
        bool inst=pkgInstalled(it);
        if(inst){
            auto *badge=new QLabel("Installed");
            badge->setStyleSheet("background:rgba(48,209,88,60);border-radius:9px;padding:3px 9px;font-weight:600;background-clip:padding;");
            top->addWidget(badge);
        }
        l->addLayout(top);
        auto *n=new QLabel(it.name); n->setStyleSheet("font-weight:700;font-size:15px;background:transparent;");
        l->addWidget(n);
        auto *d=new QLabel(it.desc); d->setObjectName("muted"); d->setWordWrap(true);
        l->addWidget(d);
        l->addStretch();
        auto *b=new QPushButton(inst?"Remove":"Get");
        if(!inst) b->setObjectName("primary");
        connect(b,&QPushButton::clicked,this,[this,it,inst]{ storeAction(it,!inst); });
        l->addWidget(b);
        return w;
    }
    void fillGrid(const QList<StoreItem> &items){
        clearGrid(); int r=0,c=0;
        for(auto &it: items){
            grid->addWidget(card(it),r,c);
            if(++c>2){ c=0; r++; }
        }
        if(items.isEmpty()){
            auto *e=new QLabel("Nothing here yet."); e->setObjectName("muted");
            grid->addWidget(e,0,0);
        }
        grid->setRowStretch(r+1,1);
        fadeContent(gridHost);
    }
    void markCat(const QString &cat){
        for(auto *b: catBtns) b->setProperty("sel", b->property("cat").toString()==cat);
        applyStyle(this);
    }
    void showCat(const QString &cat){
        curCat=cat; heading->setText(cat); markCat(cat);
        sub->setText(cat=="Discover"?"Hand-picked apps for Ishu OS":
                     cat=="Installed"?"Apps already on this device":cat+" apps");
        QList<StoreItem> items;
        for(auto &it: catalog()){
            if(cat=="Installed"){ if(pkgInstalled(it)) items.append(it); }
            else if(cat=="Discover"||it.cat==cat) items.append(it);
        }
        fillGrid(items);
    }
    void liveFilter(const QString &q){
        if(q.trimmed().isEmpty()){ showCat(curCat); return; }
        heading->setText("Results"); sub->setText("Matching apps — or search all packages");
        QList<StoreItem> items;
        for(auto &it: catalog())
            if(it.name.contains(q,Qt::CaseInsensitive)||it.desc.contains(q,Qt::CaseInsensitive))
                items.append(it);
        fillGrid(items);
    }
    void doSearch(const QString &q){
        if(q.trimmed().isEmpty()) return;
        heading->setText("All Packages"); sub->setText("Searching…");
        QList<StoreItem> items;
        for(auto &it: catalog())
            if(it.name.contains(q,Qt::CaseInsensitive)) items.append(it);
        QString out=runOut("apt-cache",{"search","--names-only",q},8000);
        int shown=0;
        for(auto &line: out.split('\n')){
            if(shown>=15) break;
            auto parts=line.split(" - "); if(parts.size()<2) continue;
            items.append({parts[0],parts.mid(1).join(" - ").left(72),parts[0],"Search",false});
            shown++;
        }
        if(QFile::exists("/usr/bin/flatpak")){
            QString fo=runOut("flatpak",{"search","--columns=name,description,application",q},9000);
            shown=0;
            for(auto &line: fo.split('\n')){
                if(shown>=8) break;
                auto parts=line.split('\t'); if(parts.size()<3) continue;
                items.append({parts[0],parts[1].left(72),parts[2],"Search",true});
                shown++;
            }
        }
        sub->setText(QString::number(items.size())+" packages found");
        fillGrid(items);
    }
    void storeAction(const StoreItem &it, bool install){
        QString cmd;
        if(it.flatpak){
            cmd=install? QString("command -v flatpak >/dev/null || (sudo apt-get update && sudo apt-get install -y flatpak); "
                                 "flatpak remote-add --user --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo; "
                                 "flatpak install -y --user flathub %1").arg(it.pkg)
                       : QString("flatpak uninstall -y --user %1").arg(it.pkg);
        } else {
            cmd=install? QString("sudo apt-get update && sudo apt-get install -y %1").arg(it.pkg)
                       : QString("sudo apt-get remove -y %1").arg(it.pkg);
        }
        runAction((install?"Installing ":"Removing ")+it.name, cmd);
    }
    // progress sheet with live log — no silent failures
    void runAction(const QString &title, const QString &cmd){
        auto *sheet=new QWidget(this);
        sheet->setGeometry(rect());
        sheet->setAttribute(Qt::WA_TranslucentBackground);
        auto *lay=new QVBoxLayout(sheet); lay->setAlignment(Qt::AlignCenter);
        auto *panel=new GlassPanel(); panel->setFixedSize(560,420);
        auto *pl=new QVBoxLayout(panel); pl->setContentsMargins(24,20,24,20); pl->setSpacing(10);
        auto *t=new QLabel(title); t->setObjectName("title"); pl->addWidget(t);
        auto *bar=new QSlider(Qt::Horizontal); bar->setRange(0,100); bar->setEnabled(false);
        pl->addWidget(bar);
        auto *log=new QTextEdit(); log->setReadOnly(true);
        log->setStyleSheet("font-family:monospace;font-size:11px;");
        pl->addWidget(log);
        auto *row=new QHBoxLayout(); row->addStretch();
        auto *cancel=new QPushButton("Cancel");
        auto *done=new QPushButton("Done"); done->setObjectName("primary"); done->setEnabled(false);
        row->addWidget(cancel); row->addWidget(done); pl->addLayout(row);
        lay->addWidget(panel);
        applyStyle(sheet); sheet->show(); animatePop(panel,240);
        auto *proc=new QProcess(sheet);
        proc->setProcessChannelMode(QProcess::MergedChannels);
        auto *pulse=new QTimer(sheet); int v=0, dir=2;
        connect(pulse,&QTimer::timeout,sheet,[bar,&v,&dir]{
            v+=dir; if(v>96||v<4) dir=-dir; bar->setValue(v);
        });
        pulse->start(30);
        connect(proc,&QProcess::readyReadStandardOutput,sheet,[proc,log]{
            log->append(QString::fromUtf8(proc->readAllStandardOutput()).trimmed());
            log->moveCursor(QTextCursor::End);
        });
        connect(cancel,&QPushButton::clicked,sheet,[proc]{ proc->kill(); });
        connect(done,&QPushButton::clicked,sheet,[this,sheet]{ sheet->deleteLater(); loadPkgs(true); showCat(curCat); });
        connect(proc,&QProcess::finished,sheet,
            [this,pulse,bar,done,cancel,log,title](int code,QProcess::ExitStatus){
                pulse->stop(); bar->setValue(100);
                bool ok=(code==0);
                log->append(ok?"\nFinished successfully.":"\nSomething went wrong (code "+QString::number(code)+"). Check the messages above and your connection.");
                done->setEnabled(true); cancel->setEnabled(false);
                notify("Ishu Store", ok? title+" — done" : title+" — failed");
                playSound(ok?"pop":"error");
            });
        proc->start("/bin/bash",{"-c",cmd});
    }
private:
    QLabel *heading,*sub; QWidget *gridHost; QGridLayout *grid;
    QLineEdit *search; QList<QPushButton*> catBtns; QString curCat="Discover";
};

// ---------- Settings / About ----------
class Settings : public QWidget {
public:
    Settings(bool about=false){
        setWindowTitle("Ishu Settings"); resize(920,620);
        setAttribute(Qt::WA_TranslucentBackground);
        auto *lay=new QHBoxLayout(this); lay->setContentsMargins(0,0,0,0); lay->setSpacing(0);
        auto *side=new QWidget(); side->setFixedWidth(216);
        auto *sl=new QVBoxLayout(side); sl->setContentsMargins(16,20,16,16); sl->setSpacing(4);
        auto *t=new QLabel("Ishu Settings"); t->setObjectName("title"); sl->addWidget(t);
        sl->addSpacing(10);
        pages=new QStackedWidget();
        QStringList names={"Appearance","Network","Sound","Display","Power","Users","Shortcuts","About"};
        for(int i=0;i<names.size();i++){
            auto *b=new QPushButton(names[i]); b->setObjectName("side");
            connect(b,&QPushButton::clicked,this,[this,i,b]{ select(i,b); });
            sideBtns.append(b); sl->addWidget(b);
        }
        sl->addStretch();
        pages->addWidget(appearancePage()); pages->addWidget(networkPage());
        pages->addWidget(soundPage()); pages->addWidget(displayPage());
        pages->addWidget(powerPage()); pages->addWidget(usersPage());
        pages->addWidget(shortcutsPage()); pages->addWidget(aboutPage());
        lay->addWidget(side); lay->addWidget(pages);
        applyStyle(this);
        select(about?7:0, sideBtns[about?7:0]);
        placeWindow(this); placeWindow(this); show(); animateIn(this,18,300);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        paintGlass(p,rect().adjusted(0,0,-1,-1),0,true);
        p.fillRect(QRect(0,0,216,height()),
                   darkMode()?QColor(255,255,255,14):QColor(0,0,0,10));
        p.setPen(darkMode()?QColor(255,255,255,30):QColor(0,0,0,22));
        p.drawLine(216,0,216,height());
    }
    void select(int i, QPushButton *btn){
        pages->setCurrentIndex(i);
        for(auto *b: sideBtns) b->setProperty("sel", b==btn);
        applyStyle(this);
        fadeContent(pages->currentWidget());
    }
    QWidget* page(const QString &title){
        auto *w=new QWidget(); auto *l=new QVBoxLayout(w);
        l->setContentsMargins(28,24,28,24); l->setSpacing(12);
        auto *t=new QLabel(title); t->setObjectName("bigtitle"); l->addWidget(t);
        return w;
    }
    QPushButton* switchBtn(const QString &label, bool on, std::function<void(bool)> fn){
        auto *b=new QPushButton(); b->setCheckable(true); b->setChecked(on);
        auto paint=[b,label](bool s){
            b->setText(label+"   "+(s?"On":"Off"));
            b->setStyleSheet(s?"background:#0a84ff;color:white;border:none;border-radius:12px;padding:8px 16px;font-weight:600;"
                              :"background:rgba(128,128,140,60);border:none;border-radius:12px;padding:8px 16px;");
        };
        paint(on);
        connect(b,&QPushButton::toggled,b,[paint,fn](bool s){ paint(s); fn(s); });
        return b;
    }
    QWidget* appearancePage(){
        auto *w=page("Appearance"); auto *l=(QVBoxLayout*)w->layout();
        auto *row=new QHBoxLayout(); row->setSpacing(12);
        for(bool dark: {false,true}){
            auto *card=new QPushButton(dark?"Dark":"Light");
            card->setFixedSize(170,104);
            QString wp=dark?"/usr/share/ishu/wallpaper-dark.png":"/usr/share/ishu/wallpaper-light.png";
            card->setIcon(QIcon(wp)); card->setIconSize({118,62});
            card->setStyleSheet(QString("border-radius:16px;font-weight:700;padding:8px;"
                "background:%1;color:%2;border:2px solid %3;")
                .arg(dark?"rgba(30,30,44,220)":"rgba(245,246,250,230)",
                     dark?"white":"#1c1c22",
                     darkMode()==dark?"#0a84ff":"transparent"));
            connect(card,&QPushButton::clicked,this,[dark]{ setDark(dark); notify("Appearance",dark?"Dark mode on":"Light mode on"); });
            row->addWidget(card);
        }
        row->addStretch(); l->addLayout(row);
        l->addWidget(new QLabel("Wallpaper"));
        auto *wrow=new QHBoxLayout(); wrow->setSpacing(10);
        struct WP{QString n,p;};
        for(auto &wp: QList<WP>{{"Ishu",""},{"Aurora","/usr/share/ishu/wallpaper-aurora.png"},
                                {"Sunset","/usr/share/ishu/wallpaper-sunset.png"},
                                {"Light","/usr/share/ishu/wallpaper-light.png"},
                                {"Dark","/usr/share/ishu/wallpaper-dark.png"}}){
            auto *b=new QPushButton(wp.n); b->setFixedSize(104,84); b->setToolTip(wp.n+" wallpaper");
            QString img=wp.p.isEmpty()?wallpaperPath():wp.p;
            b->setIcon(QIcon(img)); b->setIconSize({64,40});
            connect(b,&QPushButton::clicked,this,[wp]{
                writeCfg("wallpaper",wp.p); reloadShell();
                notify("Wallpaper",wp.n+" wallpaper applied");
            });
            wrow->addWidget(b);
        }
        wrow->addStretch(); l->addLayout(wrow);
        auto *trow=new QHBoxLayout(); trow->setSpacing(10);
        trow->addWidget(switchBtn("Animations",animOn(),[](bool on){ writeCfg("animations",on?"on":"off"); }));
        trow->addWidget(switchBtn("Glass Effects",effectsOn(),[](bool on){
            writeCfg("effects",on?"on":"off");
            if(on) launch("picom --config ~/.config/ishu/picom.conf -b");
            else launch("pkill picom");
        }));
        trow->addWidget(switchBtn("Sounds",readCfg("sounds","on")=="on",
            [](bool on){ writeCfg("sounds",on?"on":"off"); }));
        trow->addStretch(); l->addLayout(trow);
        auto *note=new QLabel("Liquid glass stays on by default on every machine. Turn Glass Effects off here only if it feels laggy.");
        note->setObjectName("muted"); note->setWordWrap(true); l->addWidget(note);
        l->addStretch(); return w;
    }
    QWidget* networkPage(){
        auto *w=page("Network"); auto *l=(QVBoxLayout*)w->layout();
        auto *status=new QLabel("Checking connection…"); status->setObjectName("muted");
        l->addWidget(status);
        auto *list=new QListWidget(); l->addWidget(list);
        auto refresh=[list,status]{
            list->clear();
            QString show=wifiAvailable()?runOut("iwctl",{"station","wlan0","show"},4000):"";
            status->setText(show.contains("connected")?"Wi-Fi connected":"Not connected to Wi-Fi. Wired works automatically.");
            QString out;
            if(wifiAvailable()){
                QProcess::startDetached("iwctl",{"station","wlan0","scan"});
                out=runOut("iwctl",{"station","wlan0","get-networks"},2500);
            }
            for(auto &line: out.split('\n')){
                QString s=line.trimmed();
                if(s.isEmpty()||s.startsWith("Available")||s.startsWith("Network")||s.startsWith("-")) continue;
                list->addItem(s.left(44).trimmed());
            }
            if(list->count()==0) list->addItem("No wireless networks found");
        };
        auto *row=new QHBoxLayout();
        auto *scan=new QPushButton("Scan Again");
        connect(scan,&QPushButton::clicked,this,refresh);
        auto *conn=new QPushButton("Connect"); conn->setObjectName("primary");
        connect(conn,&QPushButton::clicked,this,[list]{
            if(!list->currentItem()) return;
            QString ssid=list->currentItem()->text().split("  ").first().trimmed();
            launch(QString("qterminal -e bash -c \"iwctl station wlan0 connect '%1'; echo; echo Done. Press Enter.; read\"").arg(ssid));
        });
        row->addWidget(scan); row->addWidget(conn); row->addStretch(); l->addLayout(row);
        QTimer::singleShot(300,this,refresh);
        return w;
    }
    QWidget* soundPage(){
        auto *w=page("Sound"); auto *l=(QVBoxLayout*)w->layout();
        l->addWidget(new QLabel("Volume"));
        auto *vol=new QSlider(Qt::Horizontal); vol->setRange(0,100);
        vol->setValue(Bar::currentVolume());
        connect(vol,&QSlider::valueChanged,this,[](int v){
            QProcess::execute("wpctl",{"set-volume","@DEFAULT_AUDIO_SINK@",QString::number(v)+"%"}); QProcess::execute("amixer",{"-q","sset","Master",QString::number(v)+"%"});
        });
        l->addWidget(vol);
        auto *test=new QPushButton("Play Test Sound");
        connect(test,&QPushButton::clicked,this,[]{ playSound("login"); });
        l->addWidget(test);
        l->addStretch(); return w;
    }
    QWidget* displayPage(){
        auto *w=page("Display"); auto *l=(QVBoxLayout*)w->layout();
        auto scr=QApplication::primaryScreen()->geometry();
        auto *info=new QLabel(QString("Resolution  %1 × %2").arg(scr.width()).arg(scr.height()));
        info->setObjectName("muted"); l->addWidget(info);
        l->addWidget(new QLabel("Brightness"));
        auto *bri=new QSlider(Qt::Horizontal); bri->setRange(5,100);
        bri->setValue(Bar::currentBrightness());
        connect(bri,&QSlider::valueChanged,this,[](int v){ Bar::setBrightness(v); });
        l->addWidget(bri);
        l->addWidget(new QLabel("Display Scaling (for sharp high-resolution screens)"));
        auto *srow=new QHBoxLayout(); srow->setSpacing(8);
        for(auto &sc: QList<QPair<QString,QString>>{{"100%","1"},{"125%","1.25"},{"150%","1.5"},{"200%","2"}}){
            auto *b=new QPushButton(sc.first);
            connect(b,&QPushButton::clicked,this,[sc]{
                writeCfg("scale",sc.second);
                launch(QString("sh -c 'echo %1 > ~/.config/ishu/scale; xrandr --output $(xrandr | awk \"/ connected/{print $1; exit}\") --scale %2x%2 2>/dev/null; true'")
                    .arg(sc.second, QString::number(1.0/sc.second.toDouble(),'f',3)));
                notify("Display","Scaling set to "+sc.first+" (full effect after restart)");
            });
            srow->addWidget(b);
        }
        srow->addStretch(); l->addLayout(srow);
        l->addWidget(new QLabel("Touchpad"));
        auto *trow2=new QHBoxLayout(); trow2->setSpacing(8);
        trow2->addWidget(switchBtn("Tap to Click",readCfg("tap","on")=="on",[](bool on){
            writeCfg("tap",on?"on":"off");
            launch(QString("sh -c 'for id in $(xinput list --id-only); do xinput set-prop $id \"libinput Tapping Enabled\" %1 2>/dev/null; done; true'").arg(on?1:0));
        }));
        trow2->addWidget(switchBtn("Natural Scroll",readCfg("natscroll","off")=="on",[](bool on){
            writeCfg("natscroll",on?"on":"off");
            launch(QString("sh -c 'for id in $(xinput list --id-only); do xinput set-prop $id \"libinput Natural Scrolling Enabled\" %1 2>/dev/null; done; true'").arg(on?1:0));
        }));
        trow2->addStretch(); l->addLayout(trow2);
        l->addWidget(new QLabel("Keyboard Layout"));
        auto *krow=new QHBoxLayout(); krow->setSpacing(8);
        for(auto &kb: QList<QPair<QString,QString>>{{"English","us"},{"Urdu","pk"},{"Arabic","ara"},{"Hindi","in"}}){
            auto *b=new QPushButton(kb.first);
            connect(b,&QPushButton::clicked,this,[kb]{
                writeCfg("keyboard",kb.second);
                launch("setxkbmap "+kb.second);
                notify("Keyboard",kb.first+" layout on");
            });
            krow->addWidget(b);
        }
        krow->addStretch(); l->addLayout(krow);
        l->addStretch(); return w;
    }
    QWidget* powerPage(){
        auto *w=page("Power"); auto *l=(QVBoxLayout*)w->layout();
        QString bat="No battery found (desktop or virtual machine)";
        QDir ps("/sys/class/power_supply");
        for(auto &e: ps.entryList(QDir::Dirs|QDir::NoDotAndDotDot)){
            QFile f(ps.filePath(e+"/capacity")), s(ps.filePath(e+"/status"));
            if(f.open(QIODevice::ReadOnly)){
                bat="Battery  "+QString(f.readAll()).trimmed()+"%";
                if(s.open(QIODevice::ReadOnly)) bat+="   "+QString(s.readAll()).trimmed();
                break;
            }
        }
        auto *bl=new QLabel(bat); bl->setStyleSheet("font-size:17px;font-weight:700;background:transparent;");
        l->addWidget(bl);
        auto *row=new QHBoxLayout();
        struct B{QString n,c;};
        for(auto &it: QList<B>{{"Sleep","systemctl suspend"},{"Restart","systemctl reboot"},
                               {"Shut Down","systemctl poweroff"}}){
            auto *b=new QPushButton(it.n);
            connect(b,&QPushButton::clicked,this,[it]{ launch(it.c); });
            row->addWidget(b);
        }
        row->addStretch(); l->addLayout(row);
        auto *prow=new QHBoxLayout(); prow->setSpacing(8);
        prow->addWidget(switchBtn("Firewall",readCfg("firewall","off")=="on",[](bool on){
            writeCfg("firewall",on?"on":"off");
            launch(on?"sudo -n ufw --force enable":"sudo -n ufw disable");
            notify("Firewall",on?"Firewall on":"Firewall off");
        }));
        prow->addWidget(switchBtn("Automatic Updates",readCfg("autoupdate","off")=="on",[](bool on){
            writeCfg("autoupdate",on?"on":"off");
            launch(on?"sudo -n systemctl enable --now ishu-autoupdate.timer":"sudo -n systemctl disable --now ishu-autoupdate.timer");
        }));
        prow->addStretch(); l->addLayout(prow);
        auto *brow=new QHBoxLayout(); brow->setSpacing(8);
        auto *snap=new QPushButton("Back Up My Files");
        connect(snap,&QPushButton::clicked,this,[]{
            launch("qterminal -e bash -c \"ishu-backup; echo; echo Done. Press Enter.; read\"");
        });
        auto *trim=new QPushButton("Optimise SSD");
        connect(trim,&QPushButton::clicked,this,[]{
            launch("sudo -n fstrim -av"); notify("Power","SSD optimised");
        });
        brow->addWidget(snap); brow->addWidget(trim); brow->addStretch(); l->addLayout(brow);
        auto *pnote=new QLabel("Battery saver and thermal care run quietly in the background. VPN: put a WireGuard or OpenVPN config in ~/VPN and connect from Terminal with ishu-vpn.");
        pnote->setObjectName("muted"); pnote->setWordWrap(true); l->addWidget(pnote);
        l->addStretch(); return w;
    }
    QWidget* usersPage(){
        auto *w=page("Users"); auto *l=(QVBoxLayout*)w->layout();
        QString user=runOut("id",{"-un"},1500).trimmed();
        auto *card=new QWidget(); card->setObjectName("card");
        auto *cl=new QHBoxLayout(card); cl->setContentsMargins(18,16,18,16);
        auto *av=new QLabel(); av->setPixmap(letterTile(user,56)); cl->addWidget(av);
        auto *col=new QVBoxLayout();
        auto *n=new QLabel(user); n->setStyleSheet("font-weight:700;font-size:16px;background:transparent;");
        auto *r=new QLabel("Administrator"); r->setObjectName("muted");
        col->addWidget(n); col->addWidget(r); cl->addLayout(col); cl->addStretch();
        l->addWidget(card);
        auto *pw=new QPushButton("Change Password");
        connect(pw,&QPushButton::clicked,this,[]{
            launch("qterminal -e bash -c \"passwd; echo; echo Done. Press Enter.; read\"");
        });
        l->addWidget(pw); l->addStretch(); return w;
    }
    QWidget* shortcutsPage(){
        auto *w=page("Keyboard Shortcuts"); auto *l=(QVBoxLayout*)w->layout();
        auto *list=new QListWidget();
        struct S{QString k,d;};
        for(auto &s: QList<S>{
            {"Super + Space","Ishu Search"},{"Super + Tab","Overview of all windows"},
            {"Alt + Tab","Switch windows"},{"Super + ← / →","Snap window to side"},
            {"Super + ↑","Maximise window"},{"Super + ↓","Restore window"},
            {"Ctrl + Alt + ← / →","Switch desktop"},{"Super + 1–4","Go to desktop"},
            {"Super + T","Ishu Terminal"},{"Super + E","Ishu Files"},
            {"Super + V","Clipboard history"},{"Super + L","Lock screen"},
            {"Super + D","Show desktop"},{"Print Screen","Take screenshot"},
            {"Alt + F4","Close window"}}){
            auto *it=new QListWidgetItem(s.k+"    —    "+s.d);
            list->addItem(it);
        }
        l->addWidget(list); return w;
    }
    QWidget* aboutPage(){
        auto *w=page("About Ishu OS"); auto *l=(QVBoxLayout*)w->layout();
        auto *logo=new QLabel(); logo->setPixmap(iconPixmap("/usr/share/ishu/icons/logo.png",88));
        l->addWidget(logo);
        QString mem="?"; QFile mf("/proc/meminfo");
        if(mf.open(QIODevice::ReadOnly)){
            auto m=QRegularExpression("MemTotal:\\s*(\\d+)").match(QString(mf.readAll()));
            if(m.hasMatch()) mem=QString::number(m.captured(1).toLongLong()/1024)+" MB";
        }
        QString cpu=""; QFile cf("/proc/cpuinfo");
        if(cf.open(QIODevice::ReadOnly)){
            auto m=QRegularExpression("model name\\s*:\\s*(.+)").match(QString(cf.readAll()));
            if(m.hasMatch()) cpu=m.captured(1).trimmed();
        }
        auto *card=new QWidget(); card->setObjectName("card");
        auto *cl=new QVBoxLayout(card); cl->setContentsMargins(20,16,20,16); cl->setSpacing(8);
        auto add=[&](const QString&k,const QString&v){
            auto *h=new QHBoxLayout();
            auto *a=new QLabel(k); a->setObjectName("muted"); a->setFixedWidth(140);
            auto *b=new QLabel(v); b->setStyleSheet("font-weight:600;background:transparent;");
            h->addWidget(a); h->addWidget(b); h->addStretch(); cl->addLayout(h);
        };
        add("OS","Ishu OS 1.0"); add("Kernel","Linux "+runOut("uname",{"-r"},1500).trimmed());
        add("Desktop","Ishu Desktop"); add("Store","Ishu Store");
        add("Memory",mem);
        if(!cpu.isEmpty()) add("Processor",cpu);
        add("Device",runOut("hostname",{},1500).trimmed());
        { QString gpu=runOut("sh",{"-c","lspci 2>/dev/null | grep -iE 'vga|3d|display' | head -1 | cut -d: -f3-"},2500).trimmed();
          if(!gpu.isEmpty()) add("Graphics",gpu);
          QString vk=runOut("sh",{"-c","ls /usr/share/vulkan/icd.d/ 2>/dev/null | tr '\\n' ' '"},1500).trimmed();
          add("Vulkan", vk.isEmpty()?"Not available":"Ready");
          QString va=runOut("sh",{"-c","vainfo 2>/dev/null | grep -oE 'VAProfile[A-Za-z0-9]+' | sort -u | head -6 | tr '\\n' ' '"},4000).trimmed();
          add("Video Decode", va.isEmpty()?"Software":"Hardware (VA-API)"); }
        l->addWidget(card);
        auto *upd=new QPushButton("Check for Updates"); upd->setObjectName("primary");
        connect(upd,&QPushButton::clicked,this,[]{
            launch("qterminal -e bash -c \"sudo apt-get update && sudo apt-get upgrade -y; echo; echo Ishu OS is up to date. Press Enter.; read\"");
        });
        l->addWidget(upd);
        l->addStretch(); return w;
    }
private: QStackedWidget *pages; QList<QPushButton*> sideBtns;
};

// ---------- Search ----------
class Search : public QWidget {
public:
    Search(){
        setWindowTitle("Ishu Search");
        setWindowFlags(Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::Tool);
        setAttribute(Qt::WA_TranslucentBackground);
        resize(640,480);
        auto g=QApplication::primaryScreen()->geometry();
        move((g.width()-width())/2, g.height()/6);
        auto *outer=new QVBoxLayout(this); outer->setContentsMargins(0,0,0,0);
        auto *panel=new GlassPanel(); outer->addWidget(panel);
        auto *l=new QVBoxLayout(panel); l->setContentsMargins(20,18,20,18); l->setSpacing(10);
        input=new QLineEdit(); input->setPlaceholderText("Search apps, files and settings");
        input->setStyleSheet("font-size:17px;padding:13px 18px;border-radius:16px;");
        l->addWidget(input);
        results=new QListWidget(); l->addWidget(results);
        applyStyle(this);
        connect(input,&QLineEdit::textChanged,this,[this](const QString&q){ fill(q); });
        connect(results,&QListWidget::itemActivated,this,[this](QListWidgetItem*it){ activate(it); });
        connect(input,&QLineEdit::returnPressed,this,[this]{
            auto *it=results->currentItem()?results->currentItem()
                      :(results->count()?results->item(0):nullptr);
            if(it) activate(it);
        });
        fill(""); show(); animatePop(this,260);
        activateWindow(); input->setFocus();
    }
    void fill(const QString &q){
        results->clear();
        for(auto &a: desktopApps())
            if(q.isEmpty()||a.name.contains(q,Qt::CaseInsensitive)){
                auto *it=new QListWidgetItem(QIcon(iconPixmap(a.icon,30)),a.name);
                it->setData(Qt::UserRole,a.exec); results->addItem(it);
            }
        if(!q.isEmpty()){
            struct QS{QString n,c;};
            for(auto &s: QList<QS>{{"Appearance settings","ishu-shell settings"},
                    {"Network settings","ishu-shell settings"},{"About Ishu OS","ishu-shell about"},
                    {"Ishu Tasks","ishu-shell tasks"},{"Lock screen","ishu-shell lock"},
                    {"Screenshot","ishu-shell shot"},{"Keyboard shortcuts","ishu-shell shortcuts"}})
                if(s.n.contains(q,Qt::CaseInsensitive)){
                    auto *item=new QListWidgetItem(s.n);
                    item->setData(Qt::UserRole,s.c); results->addItem(item);
                }
            QDirIterator it(homeDir(), QDir::Files, QDirIterator::Subdirectories);
            int n=0;
            while(it.hasNext() && n<12){
                QString p=it.next();
                if(p.contains("/.")) continue;
                if(QFileInfo(p).fileName().contains(q,Qt::CaseInsensitive)){
                    auto *item=new QListWidgetItem(
                        QFileInfo(p).fileName()+"   —   "+QFileInfo(p).path());
                    item->setData(Qt::UserRole, QString("ishu-shell files '%1'").arg(QFileInfo(p).path()));
                    results->addItem(item); n++;
                }
            }
        }
        if(results->count()) results->setCurrentRow(0);
    }
    void activate(QListWidgetItem *it){ launch(it->data(Qt::UserRole).toString()); animateOutClose(this); }
    void keyPressEvent(QKeyEvent *e) override {
        if(e->key()==Qt::Key_Escape) animateOutClose(this);
        else if(e->key()==Qt::Key_Down)
            results->setCurrentRow(qMin(results->count()-1,results->currentRow()+1));
        else if(e->key()==Qt::Key_Up)
            results->setCurrentRow(qMax(0,results->currentRow()-1));
    }
private: QLineEdit *input; QListWidget *results;
};

// ---------- Apps grid ----------
class Apps : public QWidget {
public:
    Apps(){
        setWindowTitle("Ishu Apps");
        setWindowFlags(Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setGeometry(QApplication::primaryScreen()->geometry());
        auto *l=new QVBoxLayout(this); l->setContentsMargins(56,44,56,104); l->setSpacing(18);
        auto *search=new QLineEdit(); search->setPlaceholderText("Search");
        search->setFixedWidth(440);
        search->setStyleSheet("font-size:16px;padding:12px 20px;border-radius:24px;");
        auto *top=new QHBoxLayout(); top->addStretch(); top->addWidget(search); top->addStretch();
        l->addLayout(top);
        auto *scroll=new QScrollArea(); scroll->setWidgetResizable(true);
        host=new QWidget(); grid=new QGridLayout(host);
        grid->setSpacing(16); grid->setContentsMargins(6,6,6,6);
        scroll->setWidget(host); l->addWidget(scroll);
        applyStyle(this);
        connect(search,&QLineEdit::textChanged,this,[this](const QString&q){ fill(q); });
        fill(""); show(); animateIn(this,26,340);
        activateWindow(); search->setFocus();
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        QPixmap wp(wallpaperBlurPath());
        if(!wp.isNull())
            p.drawPixmap(rect(), wp.scaled(size(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation));
        p.fillRect(rect(), darkMode()?QColor(12,12,20,138):QColor(242,243,248,128));
    }
    void fill(const QString &q){
        QLayoutItem *i;
        while((i=grid->takeAt(0))){ if(i->widget()) i->widget()->deleteLater(); delete i; }
        int r=0,c=0,cols=qMax(4,(width()-130)/148);
        for(auto &a: desktopApps()){
            if(!q.isEmpty() && !a.name.contains(q,Qt::CaseInsensitive)) continue;
            auto *cell=new QWidget(); cell->setFixedSize(128,118);
            auto *cl=new QVBoxLayout(cell); cl->setContentsMargins(4,4,4,4); cl->setSpacing(6);
            auto *b=new QPushButton(); b->setFixedSize(84,84);
            b->setIcon(QIcon(iconPixmap(a.icon,76))); b->setIconSize({76,76});
            b->setStyleSheet("QPushButton{background:transparent;border:none;border-radius:22px;}"
                             "QPushButton:hover{background:rgba(255,255,255,44);}");
            auto *bh=new QHBoxLayout(); bh->addStretch(); bh->addWidget(b); bh->addStretch();
            cl->addLayout(bh);
            auto *name=new QLabel(a.name); name->setAlignment(Qt::AlignCenter);
            name->setStyleSheet(QString("font-weight:600;background:transparent;color:%1;")
                .arg(darkMode()?"white":"#1c1c22"));
            cl->addWidget(name);
            connect(b,&QPushButton::clicked,this,[this,a]{ launch(a.exec); animateOutClose(this); });
            grid->addWidget(cell,r,c);
            if(++c>=cols){ c=0; r++; }
        }
        grid->setRowStretch(r+1,1);
        fadeContent(host);
    }
    void keyPressEvent(QKeyEvent *e) override { if(e->key()==Qt::Key_Escape) animateOutClose(this); }
    void mousePressEvent(QMouseEvent *e) override {
        if(e->position().y()<44) animateOutClose(this);
    }
private: QWidget *host; QGridLayout *grid;
};

// ---------- Welcome (first run) ----------
class Welcome : public QWidget {
public:
    Welcome(){
        setWindowTitle("Welcome to Ishu OS");
        setWindowFlags(Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint);
        setAttribute(Qt::WA_TranslucentBackground);
        resize(680,520);
        auto g=QApplication::primaryScreen()->geometry();
        move((g.width()-width())/2,(g.height()-height())/2);
        auto *outer=new QVBoxLayout(this); outer->setContentsMargins(0,0,0,0);
        auto *panel=new GlassPanel(); outer->addWidget(panel);
        auto *l=new QVBoxLayout(panel); l->setContentsMargins(40,34,40,34); l->setSpacing(14);
        l->setAlignment(Qt::AlignCenter);
        auto *logo=new QLabel(); logo->setPixmap(iconPixmap("/usr/share/ishu/icons/logo.png",92));
        logo->setAlignment(Qt::AlignCenter); l->addWidget(logo);
        auto *t=new QLabel("Welcome to Ishu OS"); t->setObjectName("bigtitle");
        t->setAlignment(Qt::AlignCenter); l->addWidget(t);
        auto *sub=new QLabel("Fast, light and beautiful — even on 1 GB RAM.");
        sub->setObjectName("muted"); sub->setAlignment(Qt::AlignCenter); l->addWidget(sub);
        struct F{QString icon,title,desc;};
        for(auto &f: QList<F>{
            {"/usr/share/ishu/icons/store.png","Ishu Store","Get browsers, office, games and more in one tap."},
            {"/usr/share/ishu/icons/apps.png","Ishu Search","Press Super + Space to find anything instantly."},
            {"/usr/share/ishu/icons/settings.png","Make it yours","Light or dark, wallpapers and glass effects in Settings."}}){
            auto *row=new QHBoxLayout(); row->setSpacing(14);
            auto *ic=new QLabel(); ic->setPixmap(iconPixmap(f.icon,44)); row->addWidget(ic);
            auto *col=new QVBoxLayout(); col->setSpacing(1);
            auto *ft=new QLabel(f.title);
            ft->setStyleSheet("font-weight:700;background:transparent;");
            auto *fd=new QLabel(f.desc); fd->setObjectName("muted"); fd->setWordWrap(true);
            col->addWidget(ft); col->addWidget(fd); row->addLayout(col); row->addStretch();
            l->addLayout(row);
        }
        auto *go=new QPushButton("Get Started"); go->setObjectName("primary");
        go->setFixedHeight(44);
        connect(go,&QPushButton::clicked,this,[this]{
            writeCfg("welcomed","yes"); playSound("login");
            notify("Ishu OS","Welcome! Press Super + Space to search.");
            animateOutClose(this,240);
        });
        l->addWidget(go);
        applyStyle(this); show(); animatePop(this,380);
    }
};

// ---------- Files ----------
static QString humanSize(qint64 s){
    if(s<1024) return QString::number(s)+" B";
    if(s<1024*1024) return QString::number(s/1024.0,'f',1)+" KB";
    if(s<1024LL*1024*1024) return QString::number(s/1048576.0,'f',1)+" MB";
    return QString::number(s/1073741824.0,'f',2)+" GB";
}
static QPixmap fileTile(const QFileInfo &fi, int sz){
    if(fi.isDir()) return iconPixmap("/usr/share/ishu/icons/files.png",sz);
    QString ext=fi.suffix().toLower();
    QString label=ext.isEmpty()?"FILE":ext.left(4).toUpper();
    QPixmap pm(sz,sz); pm.fill(Qt::transparent);
    QPainter p(&pm); p.setRenderHint(QPainter::Antialiasing);
    QColor c=tileColor(ext.isEmpty()?fi.fileName():ext);
    QLinearGradient g(0,0,0,sz); g.setColorAt(0,c.lighter(130)); g.setColorAt(1,c.darker(110));
    p.setBrush(g); p.setPen(QPen(QColor(255,255,255,80),1));
    p.drawRoundedRect(QRectF(2,2,sz-4,sz-4),sz*0.24,sz*0.24);
    p.setPen(Qt::white);
    QFont f("Inter"); f.setPixelSize(qMax(9,int(sz*0.24))); f.setWeight(QFont::Bold); p.setFont(f);
    p.drawText(pm.rect(),Qt::AlignCenter,label);
    return pm;
}
class Files : public QWidget {
public:
    Files(const QString &start=""){
        setWindowTitle("Ishu Files"); resize(1040,620);
        setAttribute(Qt::WA_TranslucentBackground);
        auto *lay=new QHBoxLayout(this); lay->setContentsMargins(0,0,0,0); lay->setSpacing(0);
        auto *side=new QWidget(); side->setFixedWidth(208);
        auto *sl=new QVBoxLayout(side); sl->setContentsMargins(14,18,14,14); sl->setSpacing(3);
        auto *t=new QLabel("Ishu Files"); t->setObjectName("title"); sl->addWidget(t);
        sl->addSpacing(8);
        struct P{QString n,path;};
        QList<P> places={{"Home",homeDir()},{"Desktop",homeDir()+"/Desktop"},
            {"Documents",homeDir()+"/Documents"},{"Downloads",homeDir()+"/Downloads"},
            {"Pictures",homeDir()+"/Pictures"},{"Music",homeDir()+"/Music"},
            {"Trash","trash"}};
        for(auto &pl: places){
            auto *b=new QPushButton(pl.n); b->setObjectName("side");
            b->setProperty("path",pl.path);
            connect(b,&QPushButton::clicked,this,[this,pl]{ go(pl.path); });
            placeBtns.append(b); sl->addWidget(b);
        }
        sl->addStretch();
        storageLbl=new QLabel(); storageLbl->setObjectName("muted");
        storageLbl->setWordWrap(true); sl->addWidget(storageLbl);
        auto *main=new QWidget();
        auto *ml=new QVBoxLayout(main); ml->setContentsMargins(16,14,16,12); ml->setSpacing(10);
        auto *tools=new QHBoxLayout(); tools->setSpacing(6);
        auto mkBtn=[&](const QString &txt, const QString &tip){
            auto *b=new QPushButton(txt); b->setToolTip(tip); b->setFixedWidth(40);
            tools->addWidget(b); return b;
        };
        auto *back=mkBtn("←","Back"), *fwd=mkBtn("→","Forward"), *up=mkBtn("↑","Up");
        connect(back,&QPushButton::clicked,this,[this]{ if(histIdx>0) go(hist[--histIdx],false); });
        connect(fwd,&QPushButton::clicked,this,[this]{ if(histIdx+1<hist.size()) go(hist[++histIdx],false); });
        connect(up,&QPushButton::clicked,this,[this]{
            if(cur=="trash"){ go(homeDir()); return; }
            QDir d(cur); if(d.cdUp()) go(d.path());
        });
        crumbs=new QHBoxLayout(); crumbs->setSpacing(4);
        tools->addLayout(crumbs); tools->addStretch();
        search=new QLineEdit(); search->setPlaceholderText("Search");
        search->setFixedWidth(190); search->setClearButtonEnabled(true);
        connect(search,&QLineEdit::textChanged,this,[this]{ refresh(); });
        tools->addWidget(search);
        auto *gridBtn=new QPushButton("▦"); gridBtn->setToolTip("Grid view");
        auto *listBtn=new QPushButton("☰"); listBtn->setToolTip("List view");
        connect(gridBtn,&QPushButton::clicked,this,[this]{ gridMode=true; refresh(); });
        connect(listBtn,&QPushButton::clicked,this,[this]{ gridMode=false; refresh(); });
        tools->addWidget(gridBtn); tools->addWidget(listBtn);
        ml->addLayout(tools);
        auto *body=new QHBoxLayout(); body->setSpacing(12);
        auto *scroll=new QScrollArea(); scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        host=new QWidget(); grid=new QGridLayout(host);
        grid->setSpacing(12); grid->setContentsMargins(4,4,10,4);
        scroll->setWidget(host); body->addWidget(scroll,1);
        preview=new QWidget(); preview->setFixedWidth(216); preview->setObjectName("card");
        auto *pl2=new QVBoxLayout(preview); pl2->setContentsMargins(16,16,16,16); pl2->setSpacing(8);
        prevIcon=new QLabel(); prevIcon->setAlignment(Qt::AlignCenter); pl2->addWidget(prevIcon);
        prevName=new QLabel("Home"); prevName->setAlignment(Qt::AlignCenter);
        prevName->setWordWrap(true);
        prevName->setStyleSheet("font-weight:700;background:transparent;");
        pl2->addWidget(prevName);
        prevInfo=new QLabel(); prevInfo->setObjectName("muted");
        prevInfo->setAlignment(Qt::AlignCenter); prevInfo->setWordWrap(true);
        pl2->addWidget(prevInfo);
        auto *openBtn=new QPushButton("Open"); openBtn->setObjectName("primary");
        connect(openBtn,&QPushButton::clicked,this,[this]{ if(!selPath.isEmpty()) openPath(selPath); });
        pl2->addWidget(openBtn);
        pl2->addStretch();
        body->addWidget(preview);
        ml->addLayout(body,1);
        status=new QLabel(); status->setObjectName("muted"); ml->addWidget(status);
        lay->addWidget(side); lay->addWidget(main,1);
        applyStyle(this);
        QString s=start;
        if(s.isEmpty()||s=="trash") go(s=="trash"?"trash":homeDir());
        else go(QFileInfo(s).isDir()?s:QFileInfo(s).path());
        QStorageInfo st(homeDir());
        placeWindow(this);
        storageLbl->setText(QString("Storage\n%1 free of %2")
            .arg(humanSize(st.bytesAvailable()),humanSize(st.bytesTotal())));
        placeWindow(this); show(); animateIn(this,18,300);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        paintGlass(p,rect().adjusted(0,0,-1,-1),0,true);
        p.fillRect(QRect(0,0,208,height()),
                   darkMode()?QColor(255,255,255,14):QColor(0,0,0,10));
        p.setPen(darkMode()?QColor(255,255,255,30):QColor(0,0,0,22));
        p.drawLine(208,0,208,height());
    }
    QString realPath() const {
        return cur=="trash"? homeDir()+"/.local/share/Trash/files" : cur;
    }
    void resizeEvent(QResizeEvent*) override {
        if(preview) preview->setVisible(width()>=820);
    }
    void go(const QString &path, bool push=true){
        cur=path;
        if(push){
            while(hist.size()>histIdx+1) hist.removeLast();
            hist.append(path); histIdx=hist.size()-1;
        }
        for(auto *b: placeBtns)
            b->setProperty("sel", b->property("path").toString()==path);
        applyStyle(this);
        buildCrumbs(); refresh();
        if(selPath.isEmpty()){
            QFileInfo fi(realPath());
            prevName->setText(cur=="trash"?"Trash":(fi.fileName().isEmpty()?"Home":fi.fileName()));
            QStorageInfo st2(homeDir());
            prevInfo->setText(QString("Folder\n\n%1 free of %2\n\nPick a file to preview it here.\nRight-click for actions.")
                .arg(humanSize(st2.bytesAvailable()),humanSize(st2.bytesTotal())));
            prevIcon->setPixmap(iconPixmap("/usr/share/ishu/icons/files.png",72));
        }
    }
    void buildCrumbs(){
        QLayoutItem *i;
        while((i=crumbs->takeAt(0))){ if(i->widget()) i->widget()->deleteLater(); delete i; }
        if(cur=="trash"){
            auto *b=new QPushButton("Trash"); b->setObjectName("side");
            crumbs->addWidget(b); return;
        }
        QStringList parts=cur.split('/',Qt::SkipEmptyParts);
        QString acc;
        auto *root=new QPushButton("/"); root->setObjectName("side");
        connect(root,&QPushButton::clicked,this,[this]{ go("/"); });
        crumbs->addWidget(root);
        for(auto &part: parts){
            acc+="/"+part;
            auto *sep=new QLabel("›"); sep->setObjectName("muted"); crumbs->addWidget(sep);
            auto *b=new QPushButton(part); b->setObjectName("side");
            QString target=acc;
            connect(b,&QPushButton::clicked,this,[this,target]{ go(target); });
            crumbs->addWidget(b);
        }
    }
    void refresh(){
        QLayoutItem *i;
        while((i=grid->takeAt(0))){ if(i->widget()) i->widget()->deleteLater(); delete i; }
        QDir d(realPath());
        QString q=search?search->text().trimmed():"";
        auto entries=d.entryInfoList(QDir::AllEntries|QDir::NoDotAndDotDot,
                                     QDir::DirsFirst|QDir::Name);
        int shown=0, r=0, c=0;
        int cols=gridMode?qMax(2,(width()-480)/142):1;
        for(auto &fi: entries){
            if(fi.fileName().startsWith('.') && cur!=homeDir()) continue;
            if(!q.isEmpty() && !fi.fileName().contains(q,Qt::CaseInsensitive)) continue;
            grid->addWidget(cell(fi),r,c);
            shown++;
            if(++c>=cols){ c=0; r++; }
        }
        if(shown==0){
            auto *e=new QLabel(cur=="trash"?"Trash is empty":"This folder is empty");
            e->setObjectName("muted"); grid->addWidget(e,0,0);
        }
        grid->setRowStretch(r+1,1);
        status->setText(QString::number(shown)+" items");
        fadeContent(host);
    }
    QWidget* cell(const QFileInfo &fi){
        auto *w=new QWidget();
        w->setFixedSize(gridMode?128:560, gridMode?118:44);
        w->setCursor(Qt::PointingHandCursor);
        QString path=fi.absoluteFilePath();
        if(gridMode){
            auto *l=new QVBoxLayout(w); l->setContentsMargins(4,6,4,4); l->setSpacing(5);
            auto *ic=new QLabel(); ic->setPixmap(fileTile(fi,58));
            ic->setAlignment(Qt::AlignCenter); l->addWidget(ic);
            auto *n=new QLabel(fi.fileName()); n->setAlignment(Qt::AlignCenter);
            n->setWordWrap(true);
            n->setStyleSheet("font-size:12px;font-weight:600;background:transparent;");
            l->addWidget(n);
        } else {
            auto *l=new QHBoxLayout(w); l->setContentsMargins(8,4,8,4); l->setSpacing(12);
            auto *ic=new QLabel(); ic->setPixmap(fileTile(fi,32)); l->addWidget(ic);
            auto *n=new QLabel(fi.fileName());
            n->setStyleSheet("font-weight:600;background:transparent;");
            l->addWidget(n); l->addStretch();
            auto *sz=new QLabel(fi.isDir()?"Folder":humanSize(fi.size()));
            sz->setObjectName("muted"); l->addWidget(sz);
            auto *dt=new QLabel(fi.lastModified().toString("d MMM yyyy"));
            dt->setObjectName("muted"); l->addWidget(dt);
        }
        w->installEventFilter(this);
        w->setProperty("path",path);
        return w;
    }
    bool eventFilter(QObject *obj, QEvent *ev) override {
        QWidget *w=qobject_cast<QWidget*>(obj);
        if(w && !w->property("path").toString().isEmpty()){
            QString path=w->property("path").toString();
            if(ev->type()==QEvent::MouseButtonPress){
                auto *me=(QMouseEvent*)ev;
                select(path);
                if(me->button()==Qt::RightButton) contextMenu(path,me->globalPosition().toPoint());
                return true;
            }
            if(ev->type()==QEvent::MouseButtonDblClick){ openPath(path); return true; }
        }
        return QWidget::eventFilter(obj,ev);
    }
    void select(const QString &path){
        selPath=path;
        QFileInfo fi(path);
        QString ext=fi.suffix().toLower();
        if(QStringList({"png","jpg","jpeg","gif","bmp","webp"}).contains(ext)){
            QPixmap pm(path);
            prevIcon->setPixmap(pm.scaled(184,150,Qt::KeepAspectRatio,Qt::SmoothTransformation));
        } else prevIcon->setPixmap(fileTile(fi,84));
        prevName->setText(fi.fileName());
        QString info=(fi.isDir()?"Folder":humanSize(fi.size()))+"\n"+
                     fi.lastModified().toString("d MMM yyyy  HH:mm");
        if(QStringList({"txt","md","log","sh","json","ini","conf"}).contains(ext)){
            QFile f(path);
            if(f.open(QIODevice::ReadOnly))
                info+="\n\n"+QString::fromUtf8(f.read(300)).trimmed();
        }
        prevInfo->setText(info);
    }
    void openPath(const QString &path){
        QFileInfo fi(path);
        if(fi.isDir()){ go(path); return; }
        QString ext=fi.suffix().toLower();
        if(QStringList({"png","jpg","jpeg","gif","bmp","webp","svg"}).contains(ext))
            launch(QString("ishu-shell viewer '%1'").arg(path));
        else if(QStringList({"txt","md","log","sh","json","ini","conf","cpp","py"}).contains(ext))
            launch(QString("ishu-shell notes '%1'").arg(path));
        else launch(QString("xdg-open '%1'").arg(path));
    }
    void contextMenu(const QString &path, QPoint pos){
        QMenu m; applyStyle(&m);
        QAction *open=m.addAction("Open");
        QAction *term=m.addAction("Open Terminal Here");
        QAction *copy=m.addAction("Copy Path");
        QAction *ren=m.addAction("Rename");
        QAction *del=m.addAction(cur=="trash"?"Delete Forever":"Move to Trash");
        QAction *sel=m.exec(pos);
        QFileInfo fi(path);
        if(sel==open) openPath(path);
        else if(sel==term)
            launch(QString("qterminal --workdir '%1'").arg(fi.isDir()?path:fi.path()));
        else if(sel==copy){
            QApplication::clipboard()->setText(path);
            notify("Ishu Files","Path copied");
        } else if(sel==ren){
            launch(QString("qterminal -e bash -c \"read -p 'New name: ' n; mv '%1' '%2/'\\\"$n\\\"\"")
                   .arg(path,fi.path()));
        } else if(sel==del){
            if(cur=="trash"){
                QProcess::execute("rm",{"-rf",path});
            } else {
                QString trash=homeDir()+"/.local/share/Trash/files";
                QDir().mkpath(trash);
                QString dest=trash+"/"+fi.fileName();
                if(QFile::exists(dest)) dest+="-"+QString::number(QDateTime::currentSecsSinceEpoch());
                if(!QFile::rename(path,dest))
                    QProcess::execute("mv",{path,dest});
                notify("Ishu Files",fi.fileName()+" moved to Trash");
            }
            refresh();
        }
    }
private:
    QString cur, selPath; QStringList hist; int histIdx=-1;
    bool gridMode=true;
    QWidget *host,*preview; QGridLayout *grid;
    QHBoxLayout *crumbs; QLineEdit *search;
    QLabel *status,*storageLbl,*prevIcon,*prevName,*prevInfo;
    QList<QPushButton*> placeBtns;
};

// ---------- Notes ----------
class Notes : public QWidget {
public:
    Notes(const QString &file=""){
        setWindowTitle("Ishu Notes"); resize(920,600);
        setAttribute(Qt::WA_TranslucentBackground);
        notesDir=homeDir()+"/Documents/Notes";
        QDir().mkpath(notesDir);
        auto *lay=new QHBoxLayout(this); lay->setContentsMargins(0,0,0,0); lay->setSpacing(0);
        auto *side=new QWidget(); side->setFixedWidth(248);
        auto *sl=new QVBoxLayout(side); sl->setContentsMargins(14,18,14,14); sl->setSpacing(8);
        auto *t=new QLabel("Ishu Notes"); t->setObjectName("title"); sl->addWidget(t);
        search=new QLineEdit(); search->setPlaceholderText("Search notes");
        search->setClearButtonEnabled(true);
        connect(search,&QLineEdit::textChanged,this,[this]{ refreshList(); });
        sl->addWidget(search);
        list=new QListWidget(); sl->addWidget(list,1);
        connect(list,&QListWidget::itemClicked,this,[this](QListWidgetItem*it){
            openNote(it->data(Qt::UserRole).toString());
        });
        auto *row=new QHBoxLayout();
        auto *nw=new QPushButton("New Note"); nw->setObjectName("primary");
        connect(nw,&QPushButton::clicked,this,[this]{ newNote(); });
        auto *del=new QPushButton("Delete");
        connect(del,&QPushButton::clicked,this,[this]{ deleteNote(); });
        row->addWidget(nw); row->addWidget(del); sl->addLayout(row);
        auto *main=new QWidget();
        auto *ml=new QVBoxLayout(main); ml->setContentsMargins(18,16,18,12); ml->setSpacing(8);
        titleLbl=new QLabel("Note");
        titleLbl->setStyleSheet("font-size:18px;font-weight:700;background:transparent;");
        ml->addWidget(titleLbl);
        editor=new QTextEdit();
        editor->setStyleSheet("font-size:15px;line-height:1.5;padding:16px;");
        editor->setPlaceholderText("Start writing…");
        connect(editor,&QTextEdit::textChanged,this,[this]{ scheduleSave(); });
        ml->addWidget(editor,1);
        status=new QLabel(); status->setObjectName("muted"); ml->addWidget(status);
        lay->addWidget(side); lay->addWidget(main,1);
        applyStyle(this);
        refreshList();
        if(!file.isEmpty() && QFile::exists(file)) openNote(file);
        else if(list->count()){ list->setCurrentRow(0); openNote(list->item(0)->data(Qt::UserRole).toString()); }
        else newNote();
        placeWindow(this); show(); animateIn(this,18,300);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        paintGlass(p,rect().adjusted(0,0,-1,-1),0,true);
        p.fillRect(QRect(0,0,248,height()),
                   darkMode()?QColor(255,255,255,14):QColor(0,0,0,10));
        p.setPen(darkMode()?QColor(255,255,255,30):QColor(0,0,0,22));
        p.drawLine(248,0,248,height());
    }
    void refreshList(){
        list->clear();
        QDir d(notesDir);
        QString q=search?search->text().trimmed():"";
        for(auto &fi: d.entryInfoList({"*.txt"},QDir::Files,QDir::Time)){
            if(!q.isEmpty() && !fi.baseName().contains(q,Qt::CaseInsensitive)) continue;
            auto *it=new QListWidgetItem(fi.baseName()+"\n"+fi.lastModified().toString("d MMM  HH:mm"));
            it->setData(Qt::UserRole,fi.absoluteFilePath());
            list->addItem(it);
        }
    }
    void openNote(const QString &path){
        saveNow();
        curFile=path;
        QFile f(path);
        QString text;
        if(f.open(QIODevice::ReadOnly)) text=QString::fromUtf8(f.readAll());
        editor->blockSignals(true); editor->setPlainText(text); editor->blockSignals(false);
        titleLbl->setText(QFileInfo(path).baseName());
        updateStatus();
        fadeContent(editor);
    }
    void newNote(){
        QString name="Note "+QDateTime::currentDateTime().toString("d MMM HH-mm-ss");
        QString path=notesDir+"/"+name+".txt";
        QFile f(path); if(f.open(QIODevice::WriteOnly)) f.write("");
        refreshList(); openNote(path);
        editor->setFocus();
    }
    void deleteNote(){
        if(curFile.isEmpty()) return;
        QFile::remove(curFile); curFile="";
        refreshList();
        if(list->count()) openNote(list->item(0)->data(Qt::UserRole).toString());
        else newNote();
        notify("Ishu Notes","Note deleted");
    }
    void scheduleSave(){
        updateStatus();
        QTimer::singleShot(700,this,[this]{ saveNow(); });
    }
    void saveNow(){
        if(curFile.isEmpty() || !editor) return;
        QFile f(curFile);
        if(f.open(QIODevice::WriteOnly|QIODevice::Truncate))
            f.write(editor->toPlainText().toUtf8());
    }
    void updateStatus(){
        int words=editor->toPlainText().split(QRegularExpression("\\s+"),Qt::SkipEmptyParts).size();
        status->setText(QString::number(words)+" words · Saved automatically");
    }
    void closeEvent(QCloseEvent *e) override { saveNow(); QWidget::closeEvent(e); }
private:
    QString notesDir, curFile;
    QListWidget *list; QLineEdit *search;
    QTextEdit *editor; QLabel *titleLbl,*status;
};

// ---------- Task Manager ----------
class Graph : public QWidget {
public:
    Graph(const QColor &c): col(c){ setFixedHeight(74); }
    void push(double v){ vals.append(qBound(0.0,v,100.0)); while(vals.size()>60) vals.removeFirst(); update(); }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        QPainterPath path;
        if(vals.size()>1){
            for(int i=0;i<vals.size();i++){
                double x=width()-(vals.size()-1-i)*(width()/59.0);
                double y=height()-4-(height()-10)*vals[i]/100.0;
                if(i==0) path.moveTo(x,y); else path.lineTo(x,y);
            }
            QPainterPath fill=path;
            fill.lineTo(width(),height()); fill.lineTo(width()-(vals.size()-1)*(width()/59.0),height()); fill.closeSubpath();
            QColor fc=col; fc.setAlpha(52); p.fillPath(fill,fc);
            p.setPen(QPen(col,2.2)); p.drawPath(path);
        }
    }
private: QColor col; QList<double> vals;
};
struct ProcInfo{ int pid; QString name; double cpu; long rssKB; };
class Tasks : public QWidget {
public:
    Tasks(){
        setWindowTitle("Ishu Tasks"); resize(980,620);
        setAttribute(Qt::WA_TranslucentBackground);
        auto *l=new QVBoxLayout(this); l->setContentsMargins(22,18,22,16); l->setSpacing(12);
        auto *head=new QHBoxLayout();
        auto *t=new QLabel("Ishu Tasks"); t->setObjectName("bigtitle"); head->addWidget(t);
        head->addStretch();
        search=new QLineEdit(); search->setPlaceholderText("Search processes");
        search->setFixedWidth(220); search->setClearButtonEnabled(true);
        connect(search,&QLineEdit::textChanged,this,[this]{ fillTable(); });
        head->addWidget(search);
        l->addLayout(head);
        auto *cards=new QHBoxLayout(); cards->setSpacing(12);
        auto mkCard=[&](const QString &name, const QColor &c, Graph* &g, QLabel* &val){
            auto *card=new QWidget(); card->setObjectName("card");
            auto *cl=new QVBoxLayout(card); cl->setContentsMargins(16,12,16,10); cl->setSpacing(4);
            auto *n=new QLabel(name); n->setObjectName("muted"); cl->addWidget(n);
            val=new QLabel("—");
            val->setStyleSheet("font-size:21px;font-weight:800;background:transparent;");
            cl->addWidget(val);
            g=new Graph(c); cl->addWidget(g);
            cards->addWidget(card,1);
        };
        mkCard("Processor",QColor(10,132,255),cpuGraph,cpuVal);
        mkCard("Memory",QColor(48,209,88),memGraph,memVal);
        mkCard("Swap",QColor(255,159,10),swapGraph,swapVal);
        l->addLayout(cards);
        table=new QTableWidget(0,4);
        table->setHorizontalHeaderLabels({"App","Processor","Memory","PID"});
        table->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch);
        table->verticalHeader()->hide();
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setShowGrid(false);
        l->addWidget(table,1);
        auto *row=new QHBoxLayout();
        summary=new QLabel(); summary->setObjectName("muted"); row->addWidget(summary);
        row->addStretch();
        auto *end=new QPushButton("End Task"); end->setObjectName("danger");
        connect(end,&QPushButton::clicked,this,[this]{ endTask(); });
        row->addWidget(end);
        l->addLayout(row);
        applyStyle(this);
        placeWindow(this); show(); animateIn(this,18,300);
        sample(); fillTable();
        auto *timer=new QTimer(this);
        connect(timer,&QTimer::timeout,this,[this]{ sample(); fillTable(); });
        timer->start(1500);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); paintGlass(p,rect().adjusted(0,0,-1,-1),0,true);
    }
    void sample(){
        // total cpu
        QFile sf("/proc/stat");
        long long total=0,idle=0;
        if(sf.open(QIODevice::ReadOnly)){
            QString line=QString(sf.readLine());
            auto parts=line.split(QRegularExpression("\\s+"),Qt::SkipEmptyParts);
            for(int i=1;i<parts.size();i++) total+=parts[i].toLongLong();
            if(parts.size()>4) idle=parts[4].toLongLong();
        }
        double cpuPct=0;
        if(prevTotal>0 && total>prevTotal)
            cpuPct=100.0*(1.0-double(idle-prevIdle)/double(total-prevTotal));
        long long dTotal=qMax(1LL,total-prevTotal);
        prevTotal=total; prevIdle=idle;
        // memory
        long memT=0,memA=0,swapT=0,swapF=0;
        QFile mf("/proc/meminfo");
        if(mf.open(QIODevice::ReadOnly)){
            QString all=mf.readAll();
            auto get=[&](const QString &k){
                auto m=QRegularExpression(k+":\\s*(\\d+)").match(all);
                return m.hasMatch()?m.captured(1).toLong():0;
            };
            memT=get("MemTotal"); memA=get("MemAvailable");
            swapT=get("SwapTotal"); swapF=get("SwapFree");
        }
        double memPct=memT?100.0*(memT-memA)/memT:0;
        double swapPct=swapT?100.0*(swapT-swapF)/swapT:0;
        cpuGraph->push(cpuPct); memGraph->push(memPct); swapGraph->push(swapPct);
        cpuVal->setText(QString::number(cpuPct,'f',0)+"%");
        memVal->setText(humanSize((memT-memA)*1024)+" / "+humanSize(memT*1024));
        swapVal->setText(swapT?humanSize((swapT-swapF)*1024):"Off");
        // processes
        procs.clear();
        QDir proc("/proc");
        QMap<int,long long> newTicks;
        for(auto &e: proc.entryList(QDir::Dirs|QDir::NoDotAndDotDot)){
            bool ok; int pid=e.toInt(&ok); if(!ok) continue;
            QFile cf("/proc/"+e+"/cmdline");
            if(!cf.open(QIODevice::ReadOnly)) continue;
            QString cmd=QString::fromUtf8(cf.readAll()).replace('\0',' ').trimmed();
            if(cmd.isEmpty()) continue;
            QFile stf("/proc/"+e+"/stat");
            if(!stf.open(QIODevice::ReadOnly)) continue;
            QString stat=QString(stf.readAll());
            int rp=stat.lastIndexOf(')');
            auto fields=stat.mid(rp+2).split(' ');
            if(fields.size()<13) continue;
            long long ticks=fields[11].toLongLong()+fields[12].toLongLong();
            newTicks[pid]=ticks;
            double pcpu=0;
            if(prevTicks.contains(pid))
                pcpu=100.0*(ticks-prevTicks[pid])/double(dTotal)*
                     QThread::idealThreadCount();
            long rss=0;
            QFile sm("/proc/"+e+"/status");
            if(sm.open(QIODevice::ReadOnly)){
                auto m=QRegularExpression("VmRSS:\\s*(\\d+)").match(QString(sm.readAll()));
                if(m.hasMatch()) rss=m.captured(1).toLong();
            }
            QString name=cmd.split(' ').first().split('/').last();
            if(name=="ishu-shell"){
                QString mode=cmd.split(' ').value(1);
                name=mode=="desktop"?"Ishu Desktop":"Ishu "+mode;
            }
            procs.append({pid,name,qMax(0.0,pcpu),rss});
        }
        prevTicks=newTicks;
        std::sort(procs.begin(),procs.end(),[](const ProcInfo&a,const ProcInfo&b){
            return a.rssKB>b.rssKB;
        });
        summary->setText(QString::number(procs.size())+" processes · updates every second");
    }
    void fillTable(){
        QString q=search?search->text().trimmed():"";
        QList<ProcInfo> rows;
        for(auto &p: procs)
            if(q.isEmpty()||p.name.contains(q,Qt::CaseInsensitive)) rows.append(p);
        table->setRowCount(qMin(rows.size(),60));
        for(int i=0;i<qMin(rows.size(),60);i++){
            auto &p=rows[i];
            auto *n=new QTableWidgetItem(p.name);
            n->setData(Qt::UserRole,p.pid);
            table->setItem(i,0,n);
            table->setItem(i,1,new QTableWidgetItem(QString::number(p.cpu,'f',1)+"%"));
            table->setItem(i,2,new QTableWidgetItem(humanSize(p.rssKB*1024)));
            table->setItem(i,3,new QTableWidgetItem(QString::number(p.pid)));
        }
    }
    void endTask(){
        int r=table->currentRow(); if(r<0) return;
        int pid=table->item(r,0)->data(Qt::UserRole).toInt();
        QString name=table->item(r,0)->text();
        if(pid==(int)getpid()){ notify("Ishu Tasks","That is this app itself"); return; }
        QProcess::execute("kill",{QString::number(pid)});
        notify("Ishu Tasks",name+" ended");
        QTimer::singleShot(600,this,[this]{ sample(); fillTable(); });
    }
private:
    Graph *cpuGraph,*memGraph,*swapGraph;
    QLabel *cpuVal,*memVal,*swapVal,*summary;
    QTableWidget *table; QLineEdit *search;
    QList<ProcInfo> procs;
    long long prevTotal=0,prevIdle=0;
    QMap<int,long long> prevTicks;
};

// ---------- Calculator ----------
class Calc : public QWidget {
public:
    Calc(){
        setWindowTitle("Calculator"); resize(330,480);
        setAttribute(Qt::WA_TranslucentBackground);
        auto *l=new QVBoxLayout(this); l->setContentsMargins(18,18,18,18); l->setSpacing(10);
        display=new QLabel("0"); display->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
        display->setStyleSheet("font-size:42px;font-weight:300;background:transparent;");
        l->addWidget(display);
        exprLbl=new QLabel(); exprLbl->setAlignment(Qt::AlignRight);
        exprLbl->setObjectName("muted"); l->addWidget(exprLbl);
        auto *grid=new QGridLayout(); grid->setSpacing(9);
        QStringList keys={"C","⌫","%","÷","7","8","9","×","4","5","6","−",
                          "1","2","3","+","±","0",".","="};
        for(int i=0;i<keys.size();i++){
            auto *b=new QPushButton(keys[i]); b->setFixedSize(64,56);
            bool op=QStringList({"÷","×","−","+","="}).contains(keys[i]);
            bool fn=QStringList({"C","⌫","%","±"}).contains(keys[i]);
            b->setStyleSheet(QString("border-radius:28px;font-size:19px;font-weight:600;border:none;"
                "background:%1;color:%2;")
                .arg(op?"#ff9f0a":fn?"rgba(165,165,180,200)":"rgba(90,90,105,190)",
                     op||fn?"white":"white"));
            connect(b,&QPushButton::clicked,this,[this,k=keys[i]]{ press(k); });
            grid->addWidget(b,i/4,i%4);
        }
        l->addLayout(grid);
        applyStyle(this); show(); animatePop(this,280);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); paintGlass(p,rect().adjusted(0,0,-1,-1),0,true);
    }
    void press(const QString &k){
        playSound("pop");
        if(k=="C"){ expr=""; display->setText("0"); exprLbl->clear(); return; }
        if(k=="⌫"){ expr.chop(1); }
        else if(k=="="){
            double v=eval(expr);
            exprLbl->setText(expr+" =");
            expr=QString::number(v,'g',12);
            display->setText(expr);
            return;
        }
        else if(k=="±"){ if(expr.startsWith('-')) expr.remove(0,1); else expr.prepend('-'); }
        else expr+=k;
        display->setText(expr.isEmpty()?"0":expr);
    }
    double eval(QString s){
        s.replace("×","*").replace("÷","/").replace("−","-");
        // simple two-pass evaluator
        QRegularExpression re("(-?\\d+\\.?\\d*)([+\\-*/%])(-?\\d+\\.?\\d*)");
        for(int guard=0;guard<40;guard++){
            // first * / %
            auto m=QRegularExpression("(-?\\d+\\.?\\d*)([*/%])(-?\\d+\\.?\\d*)").match(s);
            if(!m.hasMatch()) m=re.match(s);
            if(!m.hasMatch()) break;
            double a=m.captured(1).toDouble(), b=m.captured(3).toDouble(), r=0;
            QString op=m.captured(2);
            if(op=="*") r=a*b; else if(op=="/") r=b==0?0:a/b;
            else if(op=="%") r=b==0?0:fmod(a,b);
            else if(op=="+") r=a+b; else r=a-b;
            s=s.left(m.capturedStart())+QString::number(r,'g',12)+s.mid(m.capturedEnd());
        }
        return s.toDouble();
    }
private: QLabel *display,*exprLbl; QString expr;
};

// ---------- Clock ----------
class ClockApp : public QWidget {
public:
    ClockApp(){
        setWindowTitle("Clock"); resize(420,520);
        setAttribute(Qt::WA_TranslucentBackground);
        auto *l=new QVBoxLayout(this); l->setContentsMargins(24,20,24,20); l->setSpacing(10);
        l->setAlignment(Qt::AlignCenter);
        face=new QLabel(); face->setFixedSize(280,280); l->addWidget(face,0,Qt::AlignCenter);
        digital=new QLabel(); digital->setAlignment(Qt::AlignCenter);
        digital->setStyleSheet("font-size:36px;font-weight:300;background:transparent;");
        l->addWidget(digital);
        dateLbl=new QLabel(); dateLbl->setAlignment(Qt::AlignCenter);
        dateLbl->setObjectName("muted"); l->addWidget(dateLbl);
        auto *row=new QHBoxLayout();
        swLbl=new QLabel("Stopwatch  00:00.0");
        swLbl->setStyleSheet("font-weight:600;background:transparent;");
        auto *start=new QPushButton("Start");
        auto *reset=new QPushButton("Reset");
        connect(start,&QPushButton::clicked,this,[this,start]{
            if(swTimer->isActive()){ swTimer->stop(); start->setText("Start"); }
            else { swBase=swElapsed; swClock.start(); swTimer->start(50); start->setText("Stop"); }
        });
        connect(reset,&QPushButton::clicked,this,[this]{
            swElapsed=0; swLbl->setText("Stopwatch  00:00.0");
        });
        row->addWidget(swLbl); row->addStretch(); row->addWidget(start); row->addWidget(reset);
        l->addLayout(row);
        swTimer=new QTimer(this);
        connect(swTimer,&QTimer::timeout,this,[this]{
            swElapsed=swBase+swClock.elapsed();
            int s=swElapsed/1000;
            swLbl->setText(QString("Stopwatch  %1:%2.%3")
                .arg(s/60,2,10,QChar('0')).arg(s%60,2,10,QChar('0'))
                .arg((swElapsed%1000)/100));
        });
        applyStyle(this); show(); animatePop(this,280);
        auto *t=new QTimer(this);
        connect(t,&QTimer::timeout,this,[this]{ drawFace(); });
        t->start(500); drawFace();
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); paintGlass(p,rect().adjusted(0,0,-1,-1),0,true);
    }
    void drawFace(){
        QPixmap pm(280,280); pm.fill(Qt::transparent);
        QPainter p(&pm); p.setRenderHint(QPainter::Antialiasing);
        Pal pl=pal();
        p.setBrush(pl.dark?QColor(255,255,255,22):QColor(255,255,255,170));
        p.setPen(QPen(pl.dark?QColor(255,255,255,60):QColor(0,0,0,40),1));
        p.drawEllipse(6,6,268,268);
        for(int i=0;i<12;i++){
            double a=i*3.14159/6;
            int r1=i%3==0?112:122;
            p.setPen(QPen(pl.fg,i%3==0?4:2,Qt::SolidLine,Qt::RoundCap));
            p.drawLine(140+r1*qSin(a),140-r1*qCos(a),140+130*qSin(a),140-130*qCos(a));
        }
        QTime now=QTime::currentTime();
        double ha=(now.hour()%12+now.minute()/60.0)*3.14159/6;
        double ma=(now.minute()+now.second()/60.0)*3.14159/30;
        double sa=now.second()*3.14159/30;
        p.setPen(QPen(pl.fg,7,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(140,140,140+72*qSin(ha),140-72*qCos(ha));
        p.setPen(QPen(pl.fg,5,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(140,140,140+104*qSin(ma),140-104*qCos(ma));
        p.setPen(QPen(QColor(255,120,60),2,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(140,140,140+116*qSin(sa),140-116*qCos(sa));
        p.setBrush(QColor(255,120,60)); p.setPen(Qt::NoPen);
        p.drawEllipse(134,134,12,12);
        face->setPixmap(pm);
        digital->setText(now.toString("HH:mm:ss"));
        dateLbl->setText(QDate::currentDate().toString("dddd d MMMM yyyy"));
    }
private:
    QLabel *face,*digital,*dateLbl,*swLbl;
    QTimer *swTimer; QElapsedTimer swClock;
    qint64 swElapsed=0, swBase=0;
};

// ---------- Image viewer ----------
class Viewer : public QWidget {
public:
    Viewer(const QString &path){
        setWindowTitle("Ishu Viewer"); resize(900,640);
        setAttribute(Qt::WA_TranslucentBackground);
        QDir d(QFileInfo(path).path());
        for(auto &fi: d.entryInfoList({"*.png","*.jpg","*.jpeg","*.gif","*.bmp","*.webp"},
                                      QDir::Files,QDir::Name))
            files.append(fi.absoluteFilePath());
        idx=qMax(0,files.indexOf(path));
        auto *l=new QVBoxLayout(this); l->setContentsMargins(16,14,16,14); l->setSpacing(10);
        auto *tools=new QHBoxLayout();
        nameLbl=new QLabel(); nameLbl->setStyleSheet("font-weight:700;background:transparent;");
        tools->addWidget(nameLbl); tools->addStretch();
        struct B{QString n; int act;};
        for(auto &b: QList<B>{{"←",0},{"→",1},{"−",2},{"+",3},{"Fit",4}}){
            auto *btn=new QPushButton(b.n); btn->setFixedWidth(44);
            connect(btn,&QPushButton::clicked,this,[this,a=b.act]{
                if(a==0&&idx>0){ idx--; load(); }
                if(a==1&&idx+1<files.size()){ idx++; load(); }
                if(a==2){ zoom=qMax(0.1,zoom*0.8); render(); }
                if(a==3){ zoom=qMin(6.0,zoom*1.25); render(); }
                if(a==4){ zoom=0; render(); }
            });
            tools->addWidget(btn);
        }
        l->addLayout(tools);
        auto *scroll=new QScrollArea(); scroll->setWidgetResizable(true);
        img=new QLabel(); img->setAlignment(Qt::AlignCenter);
        scroll->setWidget(img); l->addWidget(scroll,1);
        applyStyle(this); load();
        placeWindow(this); show(); animateIn(this,18,300);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); paintGlass(p,rect().adjusted(0,0,-1,-1),0,true);
    }
    void load(){
        if(files.isEmpty()) return;
        pix.load(files[idx]); zoom=0;
        nameLbl->setText(QFileInfo(files[idx]).fileName()+
            QString("   %1 of %2").arg(idx+1).arg(files.size()));
        render(); fadeContent(img);
    }
    void render(){
        if(pix.isNull()){ img->setText("Could not open this image"); return; }
        QSize avail(qMax(200,width()-60),qMax(200,height()-110));
        QSize target=zoom==0? pix.size().scaled(avail,Qt::KeepAspectRatio)
                            : pix.size()*zoom;
        img->setPixmap(pix.scaled(target,Qt::KeepAspectRatio,Qt::SmoothTransformation));
    }
    void wheelEvent(QWheelEvent *e) override {
        if(e->modifiers()&Qt::ControlModifier){
            zoom=qBound(0.1,(zoom==0?1.0:zoom)*(e->angleDelta().y()>0?1.12:0.89),6.0);
            render();
        }
    }
    void resizeEvent(QResizeEvent*) override { if(zoom==0) render(); }
private:
    QStringList files; int idx=0; double zoom=0;
    QPixmap pix; QLabel *img,*nameLbl;
};

// ---------- Overview (all windows) ----------
class Overview : public QWidget {
public:
    Overview(){
        setWindowTitle("Ishu Overview");
        setWindowFlags(Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setGeometry(QApplication::primaryScreen()->geometry());
        auto *l=new QVBoxLayout(this); l->setContentsMargins(60,52,60,110); l->setSpacing(18);
        auto *head=new QHBoxLayout();
        auto *t=new QLabel("Overview");
        t->setStyleSheet("font-size:26px;font-weight:800;color:white;background:transparent;");
        head->addWidget(t); head->addStretch();
        int cd=currentDesktop();
        for(int i=0;i<4;i++){
            auto *b=new QPushButton("Desktop "+QString::number(i+1));
            b->setStyleSheet(i==cd
              ?"background:#0a84ff;color:white;border:none;border-radius:12px;padding:8px 16px;font-weight:700;"
              :"background:rgba(255,255,255,36);color:white;border:none;border-radius:12px;padding:8px 16px;");
            connect(b,&QPushButton::clicked,this,[this,i]{
                sendClientMsg(DefaultRootWindow(xDisplay()),"_NET_CURRENT_DESKTOP",i,CurrentTime);
                QTimer::singleShot(250,this,[this]{ close(); launch("ishu-shell overview"); });
            });
            head->addWidget(b);
        }
        l->addLayout(head);
        auto *scroll=new QScrollArea(); scroll->setWidgetResizable(true);
        auto *host=new QWidget(); auto *grid=new QGridLayout(host);
        grid->setSpacing(22); grid->setContentsMargins(6,6,6,6);
        scroll->setWidget(host); l->addWidget(scroll,1);
        auto wins=windowList();
        int r=0,c=0,cols=qMax(2,width()/380);
        if(wins.isEmpty()){
            auto *e=new QLabel("No open windows. Open an app from the dock.");
            e->setStyleSheet("color:white;font-size:16px;background:transparent;");
            grid->addWidget(e,0,0);
        }
        for(auto &win: wins){
            grid->addWidget(card(win),r,c);
            if(++c>=cols){ c=0; r++; }
        }
        grid->setRowStretch(r+1,1);
        applyStyle(this); show(); animateIn(this,30,340);
        activateWindow(); setFocus();
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        QLinearGradient bg(0,0,width(),height());
        bg.setColorAt(0,QColor(20,24,56)); bg.setColorAt(1,QColor(40,20,80));
        p.fillRect(rect(),bg);
        QPixmap wp(wallpaperBlurPath());
        if(!wp.isNull())
            p.drawPixmap(rect(), wp.scaled(size(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation));
        p.fillRect(rect(), QColor(8,8,16,196));
    }
    QWidget* card(const WinInfo &win){
        auto *w=new GlassPanel(); w->setFixedSize(356,252);
        auto *l=new QVBoxLayout(w); l->setContentsMargins(14,12,14,12); l->setSpacing(8);
        auto *head=new QHBoxLayout();
        auto *name=new QLabel(win.title+(win.minimized?"  (minimised)":""));
        name->setStyleSheet("font-weight:700;color:white;background:transparent;");
        head->addWidget(name); head->addStretch();
        auto *closeBtn=new QPushButton("✕");
        closeBtn->setStyleSheet("background:rgba(255,69,58,190);color:white;border:none;"
                                "border-radius:11px;padding:2px 8px;font-weight:700;");
        Window id=win.id;
        connect(closeBtn,&QPushButton::clicked,this,[this,id]{
            sendClientMsg(id,"_NET_CLOSE_WINDOW",CurrentTime,1);
            QTimer::singleShot(350,this,[this]{ close(); launch("ishu-shell overview"); });
        });
        head->addWidget(closeBtn); l->addLayout(head);
        auto *thumb=new QLabel(); thumb->setAlignment(Qt::AlignCenter);
        thumb->setFixedHeight(178);
        QPixmap shot=QApplication::primaryScreen()->grabWindow((WId)win.id);
        if(!shot.isNull() && !win.minimized)
            thumb->setPixmap(shot.scaled(328,178,Qt::KeepAspectRatio,Qt::SmoothTransformation));
        else {
            thumb->setPixmap(iconPixmap("/usr/share/ishu/icons/apps.png",84));
        }
        thumb->setCursor(Qt::PointingHandCursor);
        thumb->installEventFilter(this);
        thumb->setProperty("win",(qulonglong)win.id);
        l->addWidget(thumb);
        auto *desk=new QLabel("Desktop "+QString::number(win.desktop+1));
        desk->setStyleSheet("color:rgba(255,255,255,170);background:transparent;font-size:12px;");
        l->addWidget(desk);
        return w;
    }
    bool eventFilter(QObject *obj, QEvent *ev) override {
        QWidget *w=qobject_cast<QWidget*>(obj);
        if(w && ev->type()==QEvent::MouseButtonPress &&
           w->property("win").toULongLong()){
            activateXWindow((Window)w->property("win").toULongLong());
            animateOutClose(this,180);
            return true;
        }
        return QWidget::eventFilter(obj,ev);
    }
    void keyPressEvent(QKeyEvent *e) override { if(e->key()==Qt::Key_Escape) animateOutClose(this); }
    void mousePressEvent(QMouseEvent *e) override {
        if(e->position().y()<46) animateOutClose(this);
    }
};

// ---------- Window switcher (Alt+Tab) ----------
class Switcher : public QWidget {
public:
    Switcher(){
        setWindowTitle("Ishu Switcher");
        setWindowFlags(Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::Tool);
        setAttribute(Qt::WA_TranslucentBackground);
        wins=windowList();
        int n=qMax(1,qMin((int)wins.size(),8));
        resize(n*132+36,168);
        auto g=QApplication::primaryScreen()->geometry();
        move((g.width()-width())/2,(g.height()-height())/2);
        auto *outer=new QVBoxLayout(this); outer->setContentsMargins(0,0,0,0);
        auto *panel=new GlassPanel(); outer->addWidget(panel);
        auto *l=new QHBoxLayout(panel); l->setContentsMargins(18,16,18,16); l->setSpacing(10);
        if(wins.isEmpty()){
            auto *e=new QLabel("No open windows"); e->setObjectName("muted"); l->addWidget(e);
        }
        for(int i=0;i<qMin((int)wins.size(),8);i++){
            auto *cell=new QWidget(); cell->setFixedSize(122,132);
            auto *cl=new QVBoxLayout(cell); cl->setContentsMargins(6,8,6,6); cl->setSpacing(6);
            QPixmap shot=QApplication::primaryScreen()->grabWindow((WId)wins[i].id);
            auto *thumb=new QLabel(); thumb->setAlignment(Qt::AlignCenter);
            thumb->setFixedHeight(76);
            if(!shot.isNull() && !wins[i].minimized)
                thumb->setPixmap(shot.scaled(110,76,Qt::KeepAspectRatio,Qt::SmoothTransformation));
            else thumb->setPixmap(iconPixmap("/usr/share/ishu/icons/apps.png",56));
            cl->addWidget(thumb);
            auto *name=new QLabel(wins[i].title); name->setAlignment(Qt::AlignCenter);
            name->setWordWrap(true);
            name->setStyleSheet("font-size:12px;font-weight:600;background:transparent;");
            cl->addWidget(name);
            cells.append(cell); l->addWidget(cell);
        }
        sel=wins.size()>1?1:0;
        applyStyle(this); highlight();
        show(); animatePop(this,220);
        activateWindow(); setFocus(); grabKeyboard();
        QTimer::singleShot(6000,this,[this]{ if(isVisible()) finish(); });
    }
    void highlight(){
        for(int i=0;i<cells.size();i++)
            cells[i]->setStyleSheet(i==sel
              ?"background:rgba(10,132,255,70);border:2px solid #0a84ff;border-radius:18px;"
              :"background:transparent;border:2px solid transparent;border-radius:18px;");
    }
    void finish(){
        releaseKeyboard();
        if(sel>=0 && sel<wins.size()) activateXWindow(wins[sel].id);
        animateOutClose(this,150);
    }
    void keyPressEvent(QKeyEvent *e) override {
        if(e->key()==Qt::Key_Tab || e->key()==Qt::Key_Right){
            if(!wins.isEmpty()) sel=(sel+1)%qMin((int)wins.size(),8);
            highlight();
        } else if(e->key()==Qt::Key_Backtab || e->key()==Qt::Key_Left){
            if(!wins.isEmpty()) sel=(sel-1+qMin((int)wins.size(),8))%qMin((int)wins.size(),8);
            highlight();
        } else if(e->key()==Qt::Key_Return || e->key()==Qt::Key_Enter) finish();
        else if(e->key()==Qt::Key_Escape){ releaseKeyboard(); animateOutClose(this); }
    }
    void keyReleaseEvent(QKeyEvent *e) override {
        if(e->key()==Qt::Key_Alt && qEnvironmentVariable("ISHU_DEMO").isEmpty())
            finish();
    }
private:
    QList<WinInfo> wins; QList<QWidget*> cells; int sel=0;
};

// ---------- Clipboard history ----------
class ClipHistory : public QWidget {
public:
    ClipHistory(){
        setWindowTitle("Clipboard");
        setWindowFlags(Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::Tool);
        setAttribute(Qt::WA_TranslucentBackground);
        resize(440,420);
        auto g=QApplication::primaryScreen()->geometry();
        move((g.width()-width())/2,g.height()/5);
        auto *outer=new QVBoxLayout(this); outer->setContentsMargins(0,0,0,0);
        auto *panel=new GlassPanel(); outer->addWidget(panel);
        auto *l=new QVBoxLayout(panel); l->setContentsMargins(18,16,18,16); l->setSpacing(10);
        auto *t=new QLabel("Clipboard History"); t->setObjectName("title"); l->addWidget(t);
        auto *list=new QListWidget(); l->addWidget(list,1);
        QFile f(homeDir()+"/.cache/ishu/clipboard.txt");
        QStringList items;
        if(f.open(QIODevice::ReadOnly))
            items=QString::fromUtf8(f.readAll()).split("\n---ISHU---\n",Qt::SkipEmptyParts);
        if(items.isEmpty()){
            auto *it=new QListWidgetItem("Nothing copied yet");
            list->addItem(it);
        }
        for(auto &s: items){
            auto *it=new QListWidgetItem(s.left(90).replace('\n',' '));
            it->setData(Qt::UserRole,s); list->addItem(it);
        }
        connect(list,&QListWidget::itemActivated,this,[this](QListWidgetItem*it){
            QString s=it->data(Qt::UserRole).toString();
            if(s.isEmpty()){ close(); return; }
            QApplication::clipboard()->setText(s);
            notify("Clipboard","Copied — ready to paste");
            hide();
            QTimer::singleShot(20000,this,[]{ QApplication::quit(); });
        });
        applyStyle(this); show(); animatePop(this,240);
        activateWindow(); setFocus();
    }
    void keyPressEvent(QKeyEvent *e) override { if(e->key()==Qt::Key_Escape) animateOutClose(this); }
};

// ---------- Shortcuts help ----------
class Shortcuts : public QWidget {
public:
    Shortcuts(){
        setWindowTitle("Keyboard Shortcuts"); resize(560,560);
        setAttribute(Qt::WA_TranslucentBackground);
        auto *l=new QVBoxLayout(this); l->setContentsMargins(26,22,26,22); l->setSpacing(12);
        auto *t=new QLabel("Keyboard Shortcuts"); t->setObjectName("bigtitle"); l->addWidget(t);
        auto *list=new QListWidget();
        struct S{QString k,d;};
        for(auto &s: QList<S>{
            {"Super + Space","Ishu Search"},{"Super + Tab","Overview"},
            {"Alt + Tab","Switch windows"},{"Super + ← → ↑ ↓","Snap / maximise / restore"},
            {"Ctrl + Alt + ← →","Switch desktop"},{"Super + 1–4","Go to desktop"},
            {"Super + T","Terminal"},{"Super + E","Files"},{"Super + V","Clipboard"},
            {"Super + L","Lock"},{"Super + D","Show desktop"},
            {"Print Screen","Screenshot"},{"Alt + F4","Close window"}})
            list->addItem(s.k+"    —    "+s.d);
        l->addWidget(list,1);
        applyStyle(this); placeWindow(this); show(); animatePop(this,260);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); paintGlass(p,rect().adjusted(0,0,-1,-1),0,true);
    }
};

// ---------- Installer ----------
class Installer : public QWidget {
public:
    Installer(){
        setWindowTitle("Install Ishu OS"); resize(820,600);
        setAttribute(Qt::WA_TranslucentBackground);
        auto *lay=new QHBoxLayout(this); lay->setContentsMargins(0,0,0,0); lay->setSpacing(0);
        auto *side=new QWidget(); side->setFixedWidth(240);
        auto *sl=new QVBoxLayout(side); sl->setContentsMargins(22,26,22,22); sl->setSpacing(10);
        auto *logo=new QLabel(); logo->setPixmap(iconPixmap("/usr/share/ishu/icons/logo.png",64));
        sl->addWidget(logo);
        auto *st=new QLabel("Install\nIshu OS");
        st->setStyleSheet("font-size:26px;font-weight:800;background:transparent;");
        sl->addWidget(st);
        auto *ss=new QLabel("Fast, light and beautiful —\neven on 1 GB RAM.");
        ss->setObjectName("muted"); sl->addWidget(ss);
        sl->addStretch();
        auto *ver=new QLabel("Ishu OS 1.0"); ver->setObjectName("muted"); sl->addWidget(ver);
        auto *main=new QWidget();
        auto *l=new QVBoxLayout(main); l->setContentsMargins(28,26,28,22); l->setSpacing(12);
        auto *t=new QLabel("Choose a disk"); t->setObjectName("bigtitle"); l->addWidget(t);
        auto *sub=new QLabel("Ishu OS installs to your disk. There is no live mode.\nBack up your files first. Nothing is erased until you confirm.");
        sub->setObjectName("muted"); l->addWidget(sub);
        disks=new QComboBox(); l->addWidget(disks); refreshDisks();
        modeBox=new QComboBox();
        modeBox->addItem("Erase disk and install (clean)","erase");
        modeBox->addItem("Install alongside (keep existing system, use free space)","alongside");
        l->addWidget(modeBox);
        warnLbl=new QLabel(); warnLbl->setWordWrap(true);
        warnLbl->setStyleSheet("color:#ff9f0a;font-weight:600;background:transparent;");
        l->addWidget(warnLbl);
        connect(disks,&QComboBox::currentIndexChanged,this,[this]{ updateWarn(); });
        connect(modeBox,&QComboBox::currentIndexChanged,this,[this]{ updateWarn(); });
        updateWarn();
        user=new QLineEdit("ishu"); user->setPlaceholderText("Your name"); l->addWidget(user);
        pass=new QLineEdit(); pass->setPlaceholderText("Password");
        pass->setEchoMode(QLineEdit::Password); l->addWidget(pass);
        log=new QTextEdit(); log->setReadOnly(true);
        log->setStyleSheet("font-family:monospace;font-size:11px;");
        l->addWidget(log,1);
        progress=new QProgressBar(); progress->setRange(0,0); progress->setTextVisible(false);
        progress->setFixedHeight(6); progress->hide(); l->addWidget(progress);
        auto *row=new QHBoxLayout();
        auto *refresh=new QPushButton("Refresh Disks");
        restartBtn=new QPushButton("Restart Now"); restartBtn->setObjectName("primary");
        restartBtn->hide();
        connect(restartBtn,&QPushButton::clicked,this,[]{ launch("systemctl reboot"); });
        connect(refresh,&QPushButton::clicked,this,[this]{ refreshDisks(); });
        installBtn=new QPushButton("Install Ishu OS");
        installBtn->setObjectName("primary");
        connect(installBtn,&QPushButton::clicked,this,[this]{ startInstall(); });
        row->addWidget(refresh); row->addStretch(); row->addWidget(restartBtn); row->addWidget(installBtn);
        l->addLayout(row);
        lay->addWidget(side); lay->addWidget(main,1);
        applyStyle(this); placeWindow(this); show(); animateIn(this,18,320);
    }
    void closeEvent(QCloseEvent *e) override {
        QFile cf("/proc/cmdline");
        if(cf.open(QIODevice::ReadOnly) && QString::fromUtf8(cf.readAll()).contains("ishu.installer"))
            e->ignore(); else e->accept();
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        paintGlass(p,rect().adjusted(0,0,-1,-1),0,true);
        p.fillRect(QRect(0,0,240,height()),
                   darkMode()?QColor(255,255,255,14):QColor(0,0,0,10));
        p.setPen(darkMode()?QColor(255,255,255,30):QColor(0,0,0,22));
        p.drawLine(240,0,240,height());
    }
    void refreshDisks(){
        disks->clear();
        QString out=runOut("lsblk",{"-d","-n","-o","NAME,SIZE,MODEL,TYPE"},4000);
        for(auto &line: out.split('\n')){
            QString s=line.trimmed();
            if(s.isEmpty()||!s.endsWith("disk")) continue;
            QString name=s.split(' ').first();
            if(name.startsWith("loop")||name.startsWith("sr")||name.startsWith("fd")||name.startsWith("ram")||name.startsWith("zram")) continue;
            disks->addItem("/dev/"+name+"   "+s,"/dev/"+name);
        }
        if(disks->count()==0) disks->addItem("No disk found","");
    }
    void startInstall(){
        QString disk=disks->currentData().toString();
        if(disk.isEmpty()){ QMessageBox::warning(this,"Install Ishu OS","No disk selected."); return; }
        if(pass->text().isEmpty()){ QMessageBox::warning(this,"Install Ishu OS","Set a password first."); return; }
        QString mode=modeBox->currentData().toString();
        auto ans=QMessageBox::question(this,"Install Ishu OS",
            mode=="erase"
              ? "Erase EVERYTHING on "+disk+" and install Ishu OS?\nAll files and systems on this disk will be lost. This cannot be undone."
              : "Install Ishu OS alongside on "+disk+" using free space?\nYour existing system and files stay untouched.");
        if(ans!=QMessageBox::Yes) return;
        installBtn->setEnabled(false); disks->setEnabled(false); modeBox->setEnabled(false);
        user->setEnabled(false); pass->setEnabled(false); progress->show();
        log->append("Installing Ishu OS to "+disk+" ...");
        proc=new QProcess(this);
        proc->setProcessChannelMode(QProcess::MergedChannels);
        connect(proc,&QProcess::readyReadStandardOutput,this,[this]{
            log->append(QString::fromUtf8(proc->readAllStandardOutput()).trimmed());
            log->moveCursor(QTextCursor::End);
        });
        connect(proc,&QProcess::finished,this,[this](int code,QProcess::ExitStatus){
            progress->hide();
            if(code==0){
                log->append("\nIshu OS is installed on your disk.\nRemove the USB, then restart to use it.");
                restartBtn->show(); installBtn->hide();
            } else {
                log->append("\nInstall failed. See messages above.");
                installBtn->setEnabled(true); disks->setEnabled(true); modeBox->setEnabled(true);
                user->setEnabled(true); pass->setEnabled(true);
            }
            notify("Install Ishu OS",code==0?"Installation finished":"Installation failed");
        });
        proc->start("sudo",{"-n","/usr/local/bin/ishu-installer-backend",
                            disk,user->text().trimmed(),pass->text(),modeBox->currentData().toString()});
    }
private:
    QComboBox *disks,*modeBox; QLineEdit *user,*pass; QLabel *warnLbl;
    void updateWarn(){
        QString disk=disks->currentData().toString();
        QString parts=runOut("lsblk",{"-n","-o","NAME,FSTYPE,SIZE",disk},4000);
        bool hasFs=parts.contains("ext4")||parts.contains("ntfs")||parts.contains("vfat")||parts.contains("btrfs");
        if(modeBox->currentData().toString()=="erase")
            warnLbl->setText(hasFs?"Warning: this disk already has a system or files. Erase will delete everything on it."
                                   :"This disk looks empty. Erase will use the whole disk.");
        else
            warnLbl->setText("Alongside needs at least 12 GB of unpartitioned free space. Back up first, just in case.");
    }
    QTextEdit *log; QPushButton *installBtn; QPushButton *restartBtn=nullptr; QProgressBar *progress=nullptr; QProcess *proc=nullptr;
};

// ---------- Lock / Login ----------
static QString g_lockPass;
static int pamConv(int num, const struct pam_message **msg,
                   struct pam_response **resp, void*){
    *resp=(struct pam_response*)calloc(num,sizeof(struct pam_response));
    for(int i=0;i<num;i++)
        if(msg[i]->msg_style==PAM_PROMPT_ECHO_OFF)
            (*resp)[i].resp=strdup(g_lockPass.toUtf8().constData());
    return PAM_SUCCESS;
}
class Lock : public QWidget {
public:
    Lock(){
        setWindowTitle("Ishu OS");
        setWindowFlags(Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint);
        setGeometry(QApplication::primaryScreen()->geometry());
        auto *l=new QVBoxLayout(this); l->setContentsMargins(40,36,40,28);
        clockLbl=new QLabel(); clockLbl->setAlignment(Qt::AlignCenter);
        clockLbl->setStyleSheet("color:white;font-size:64px;font-weight:200;background:transparent;");
        l->addWidget(clockLbl);
        dateLbl=new QLabel(); dateLbl->setAlignment(Qt::AlignCenter);
        dateLbl->setStyleSheet("color:rgba(255,255,255,215);font-size:17px;font-weight:600;background:transparent;");
        l->addWidget(dateLbl);
        l->addStretch();
        QString name=runOut("id",{"-un"},1500).trimmed();
        if(name.isEmpty()) name="ishu";
        auto *avatar=new QLabel();
        QPixmap av(116,116); av.fill(Qt::transparent);
        QPainter p(&av); p.setRenderHint(QPainter::Antialiasing);
        QLinearGradient g(0,0,0,116);
        g.setColorAt(0,QColor(120,180,255)); g.setColorAt(1,QColor(140,80,240));
        p.setBrush(g); p.setPen(QPen(QColor(255,255,255,120),2));
        p.drawEllipse(3,3,110,110);
        p.setPen(Qt::white);
        QFont f("Inter"); f.setPixelSize(52); f.setWeight(QFont::Bold); p.setFont(f);
        p.drawText(av.rect(),Qt::AlignCenter,name.left(1).toUpper());
        avatar->setPixmap(av); avatar->setAlignment(Qt::AlignCenter);
        l->addWidget(avatar);
        auto *nm=new QLabel(name); nm->setAlignment(Qt::AlignCenter);
        nm->setStyleSheet("color:white;font-size:23px;font-weight:700;background:transparent;");
        l->addWidget(nm);
        l->addSpacing(8);
        pill=new QWidget(); pill->setFixedSize(300,48);
        auto *prow=new QHBoxLayout(pill); prow->setContentsMargins(18,4,6,4); prow->setSpacing(6);
        pass=new QLineEdit(); pass->setPlaceholderText("Password");
        pass->setEchoMode(QLineEdit::Password);
        pass->setStyleSheet("background:transparent;border:none;color:white;font-size:15px;");
        auto *go=new QPushButton("→");
        go->setFixedSize(38,38);
        go->setStyleSheet("background:rgba(255,255,255,70);border:none;border-radius:19px;"
                          "color:white;font-size:18px;font-weight:700;");
        connect(go,&QPushButton::clicked,this,[this]{ tryUnlock(); });
        connect(pass,&QLineEdit::returnPressed,this,[this]{ tryUnlock(); });
        prow->addWidget(pass); prow->addWidget(go);
        auto *center=new QHBoxLayout(); center->addStretch();
        center->addWidget(pill); center->addStretch();
        l->addLayout(center);
        msg=new QLabel(); msg->setAlignment(Qt::AlignCenter);
        msg->setStyleSheet("color:rgba(255,255,255,220);background:transparent;");
        l->addWidget(msg);
        l->addStretch();
        auto *power=new QHBoxLayout(); power->addStretch(); power->setSpacing(26);
        struct P{QString icon,n,c;};
        for(auto &it: QList<P>{{"☾","Sleep","systemctl suspend"},
                               {"↻","Restart","systemctl reboot"},
                               {"⏻","Shut Down","systemctl poweroff"}}){
            auto *col=new QVBoxLayout(); col->setSpacing(3);
            auto *b=new QPushButton(it.icon); b->setFixedSize(46,46);
            b->setStyleSheet("background:rgba(255,255,255,44);border:1px solid rgba(255,255,255,70);"
                             "border-radius:23px;color:white;font-size:19px;");
            connect(b,&QPushButton::clicked,this,[it]{ launch(it.c); });
            auto *lb=new QLabel(it.n); lb->setAlignment(Qt::AlignCenter);
            lb->setStyleSheet("color:rgba(255,255,255,215);font-size:12px;background:transparent;");
            col->addWidget(b,0,Qt::AlignCenter); col->addWidget(lb);
            power->addLayout(col);
        }
        power->addStretch(); l->addLayout(power);
        applyStyle(this);
        show(); animateIn(this,0,520);
        activateWindow(); pass->setFocus();
        QTimer::singleShot(300,this,[this]{ grabKeyboard(); });
        auto *t=new QTimer(this);
        connect(t,&QTimer::timeout,this,[this]{ tickClock(); });
        t->start(1000); tickClock();
    }
    void tickClock(){
        clockLbl->setText(QTime::currentTime().toString("HH:mm"));
        dateLbl->setText(QDate::currentDate().toString("dddd d MMMM"));
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        QLinearGradient bg(0,0,width(),height());
        bg.setColorAt(0,QColor(24,28,64)); bg.setColorAt(0.55,QColor(58,36,110));
        bg.setColorAt(1,QColor(10,60,110));
        p.fillRect(rect(),bg);
        if(bgPix.isNull()) bgPix.load(wallpaperBlurPath());
        if(!bgPix.isNull())
            p.drawPixmap(rect(), bgPix.scaled(size(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation));
        p.fillRect(rect(),QColor(0,0,0,52));
        // glass pill behind password
        if(pill){
            QRect r=pill->geometry();
            paintGlass(p,QRectF(r),24,true);
        }
    }
    void shake(){
        if(!animOn()) return;
        QRect end=pill->geometry();
        auto *a=new QPropertyAnimation(pill,"geometry",this);
        a->setDuration(360);
        a->setKeyValueAt(0,end);
        a->setKeyValueAt(0.2,end.translated(-12,0));
        a->setKeyValueAt(0.4,end.translated(12,0));
        a->setKeyValueAt(0.6,end.translated(-8,0));
        a->setKeyValueAt(0.8,end.translated(8,0));
        a->setKeyValueAt(1,end);
        a->setEasingCurve(QEasingCurve::OutCubic);
        a->start(QAbstractAnimation::DeleteWhenStopped);
    }
    void tryUnlock(){
        QString user=runOut("id",{"-un"},1500).trimmed();
        QString shadow=runOut("sudo",{"-n","getent","shadow",user},2000);
        QString hash=shadow.split(':').value(1);
        if(hash.isEmpty()||hash=="*"||hash=="!"){
            releaseKeyboard(); playSound("login"); animateOutClose(this,320); return;
        }
        g_lockPass=pass->text();
        struct pam_conv conv{pamConv,nullptr}; pam_handle_t *pamh=nullptr;
        int rc=pam_start("ishu-lock",user.toUtf8().constData(),&conv,&pamh);
        if(rc==PAM_SUCCESS) rc=pam_authenticate(pamh,0);
        if(pamh) pam_end(pamh,rc);
        if(rc==PAM_SUCCESS){
            releaseKeyboard(); playSound("login"); animateOutClose(this,320);
        } else {
            msg->setText("Wrong password — try again");
            pass->clear(); shake(); playSound("error");
        }
    }
private:
    QLineEdit *pass; QLabel *msg,*clockLbl,*dateLbl; QWidget *pill; QPixmap bgPix;
};

// ---------- window actions (snap / workspace / on-top / screenshot) ----------
static int snapWindow(const QString &dir){
    Window w=activeWindowId(); if(!w) return 1;
    auto scr=QApplication::primaryScreen()->geometry();
    int top=64, bottom=104;
    int W=scr.width(), H=scr.height()-top-bottom;
    Display *d=xDisplay();
    auto unmax=[&]{
        sendClientMsg(w,"_NET_WM_STATE",0,(long)xAtom("_NET_WM_STATE_MAXIMIZED_VERT"),
                      (long)xAtom("_NET_WM_STATE_MAXIMIZED_HORZ"),1);
    };
    if(dir=="left"){ unmax(); XMoveResizeWindow(d,w,0,top,W/2,H); }
    else if(dir=="right"){ unmax(); XMoveResizeWindow(d,w,W/2,top,W-W/2,H); }
    else if(dir=="topleft"){ unmax(); XMoveResizeWindow(d,w,0,top,W/2,H/2); }
    else if(dir=="topright"){ unmax(); XMoveResizeWindow(d,w,W/2,top,W-W/2,H/2); }
    else if(dir=="bottomleft"){ unmax(); XMoveResizeWindow(d,w,0,top+H/2,W/2,H-H/2); }
    else if(dir=="bottomright"){ unmax(); XMoveResizeWindow(d,w,W/2,top+H/2,W-W/2,H-H/2); }
    else if(dir=="max"){
        sendClientMsg(w,"_NET_WM_STATE",1,(long)xAtom("_NET_WM_STATE_MAXIMIZED_VERT"),
                      (long)xAtom("_NET_WM_STATE_MAXIMIZED_HORZ"),1);
    }
    else if(dir=="restore"){ unmax(); XMoveResizeWindow(d,w,W/6,top+40,W*2/3,H-80); }
    else if(dir=="center"){ unmax(); XMoveResizeWindow(d,w,W/6,top+30,W*2/3,H-60); }
    XFlush(d);
    return 0;
}
static int toggleOnTop(){
    Window w=activeWindowId(); if(!w) return 1;
    sendClientMsg(w,"_NET_WM_STATE",2,(long)xAtom("_NET_WM_STATE_ABOVE"),0,1);
    return 0;
}
static int takeScreenshot(const QString &pathArg=""){
    QDir().mkpath(homeDir()+"/Pictures");
    QString path=pathArg.isEmpty()
        ? homeDir()+"/Pictures/Screenshot-"+
          QDateTime::currentDateTime().toString("yyyy-MM-dd-HHmmss")+".png"
        : pathArg;
    QPixmap shot=QApplication::primaryScreen()->grabWindow(0);
    if(shot.save(path)){
        playSound("pop");
        notify("Screenshot","Saved to Pictures");
        printf("%s\n",qPrintable(path));
        return 0;
    }
    notify("Screenshot","Could not save screenshot");
    return 1;
}

// hot corners: top-left overview, top-right search
class Corners : public QObject {
public:
    Corners(){
        auto *t=new QTimer(this);
        connect(t,&QTimer::timeout,this,[this]{ poll(); });
        t->start(180);
    }
    void poll(){
        Display *d=xDisplay(); if(!d) return;
        Window root=DefaultRootWindow(d), child;
        int rx,ry,wx,wy; unsigned mask;
        if(!XQueryPointer(d,root,&root,&child,&rx,&ry,&wx,&wy,&mask)) return;
        auto scr=QApplication::primaryScreen()->geometry();
        QString zone;
        if(rx<=2&&ry<=2) zone="overview";
        else if(rx>=scr.width()-3&&ry<=2) zone="search";
        if(!zone.isEmpty() && zone!=last &&
           cooldown.elapsed()>1600){
            cooldown.restart();
            launch("ishu-shell "+zone);
        }
        last=zone;
    }
private: QString last; QElapsedTimer cooldown;
};

int main(int argc,char**argv){
    signal(SIGUSR1,onUsr1);
    QString mode=argc>1?argv[1]:"desktop";
    QString arg=argc>2?argv[2]:"";
    if(mode=="selftest"){
        qputenv("QT_QPA_PLATFORM","offscreen");
        QApplication app(argc,argv);
        printf("Ishu Desktop shell OK\n");
        printf("catalog=%d apps=%d dark=%d\n",(int)catalog().size(),
               (int)desktopApps().size(),darkMode()?1:0);
        return QFile::exists("/usr/share/ishu/wallpaper-dark.png")?0:1;
    }
    QApplication app(argc,argv);
    app.setApplicationName("Ishu Desktop");
    app.setOrganizationName("Ishu");
    QFont f("Inter"); f.setPixelSize(13); app.setFont(f);
    app.setStyleSheet(styleSheet());

    if(mode=="snap") return snapWindow(arg.isEmpty()?"left":arg);
    if(mode=="ontop") return toggleOnTop();
    if(mode=="workspace"){
        int n=arg.toInt();
        sendClientMsg(DefaultRootWindow(xDisplay()),"_NET_CURRENT_DESKTOP",n,CurrentTime);
        return 0;
    }
    if(mode=="shot"){
        QTimer::singleShot(350,&app,[arg]{ QApplication::exit(takeScreenshot(arg)); });
        return app.exec();
    }

    QList<QWidget*> keep;
    if(mode=="desktop"){
        keep.append(new Wallpaper());
        keep.append(new Bar());
        keep.append(new Dock());
        new Corners();
        if(readCfg("welcomed","")!="yes")
            QTimer::singleShot(1600,&app,[]{ new Welcome(); });
    }
    else if(mode=="bar") keep.append(new Bar());
    else if(mode=="dock") keep.append(new Dock());
    else if(mode=="wallpaper") keep.append(new Wallpaper());
    else if(mode=="store") keep.append(new Store());
    else if(mode=="settings") keep.append(new Settings(false));
    else if(mode=="about") keep.append(new Settings(true));
    else if(mode=="search") keep.append(new Search());
    else if(mode=="apps") keep.append(new Apps());
    else if(mode=="installer") keep.append(new Installer());
    else if(mode=="lock"||mode=="login") keep.append(new Lock());
    else if(mode=="files") keep.append(new Files(arg));
    else if(mode=="notes") keep.append(new Notes(arg));
    else if(mode=="tasks") keep.append(new Tasks());
    else if(mode=="calc") keep.append(new Calc());
    else if(mode=="clock") keep.append(new ClockApp());
    else if(mode=="viewer") keep.append(new Viewer(arg));
    else if(mode=="overview") keep.append(new Overview());
    else if(mode=="switcher") keep.append(new Switcher());
    else if(mode=="clip") keep.append(new ClipHistory());
    else if(mode=="shortcuts") keep.append(new Shortcuts());
    else if(mode=="welcome") keep.append(new Welcome());
    else if(mode=="notify"){
        QString body=argc>3?argv[3]:"";
        keep.append(new Toast(arg.isEmpty()?"Ishu OS":arg,body));
        QTimer::singleShot(6500,&app,[]{ QApplication::quit(); });
    }
    else {
        fprintf(stderr,"usage: ishu-shell desktop|store|settings|files|notes|tasks|"
                       "search|apps|overview|switcher|lock|installer|calc|clock|viewer|"
                       "clip|shortcuts|welcome|notify|shot|snap|workspace|ontop\n");
        return 2;
    }
    return app.exec();
}
