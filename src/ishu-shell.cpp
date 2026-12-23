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
#include <QFileDialog>
#include <QInputDialog>
#include <QImageReader>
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
#include <QPixmapCache>
#include <QSet>
#include <QHash>
#include <QClipboard>
#include <QMimeData>
#include <QMenu>
#include <QAction>
#include <QStorageInfo>
#include <QElapsedTimer>
#include <QThread>
#include <QTextCursor>
#include <QSharedPointer>
#include <QCloseEvent>
#include <cmath>
#include <unistd.h>
#include <pwd.h>
#include <cstdlib>
#include <cstring>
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
static int cfgInt(const QString &n,int def){ bool ok; int v=readCfg(n,QString::number(def)).toInt(&ok); return ok?v:def; }
static bool cfgBool(const QString &n,bool def){ return readCfg(n,def?"on":"off")=="on"; }
static QString preset(){ QString p=readCfg("preset","ishu");
    return (p=="frutiger"||p=="seven"||p=="eleven")?p:"ishu"; }
static bool darkMode(){ if(preset()=="frutiger") return false;
    return readCfg("theme","dark")!="light"; }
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
    QString b=p; b.replace(".png","-blur.png").replace(".jpg","-blur.jpg").replace(".jpeg","-blur.jpg");
    if(QFile::exists(b)) return b;
    return "/usr/share/ishu/wallpaper-blur.png";
}
// SECURITY: user-controlled data (SSIDs, file names/paths, search text,
// package names, wallpaper/home paths, usernames) must NEVER be interpolated
// into a shell string. Use launchArgs() for anything carrying such data.
// launch() exists ONLY for compile-time-constant internal command strings
// with no interpolation whatsoever; do not pass it variables.
static void launchArgs(const QString &prog, const QStringList &args){
    if(prog.isEmpty()) return;
    QProcess::startDetached(prog, args);
}
static void launch(const QString &cmd){
    QProcess::startDetached("/bin/sh", {"-c", cmd.trimmed()+" >/dev/null 2>&1"});
}
// Run a fixed script in a terminal. `script` must be a compile-time constant;
// any variable data goes through the environment, never into the script text,
// so it is never re-parsed by a shell (qterminal may join -e arguments).
static void launchTerminalEnv(const QString &script,
                              const QMap<QString,QString> &vars){
    QProcess proc;
    proc.setProgram("qterminal");
    proc.setArguments({"-e","bash","-c",script});
    if(!vars.isEmpty()){
        QProcessEnvironment env=QProcessEnvironment::systemEnvironment();
        for(auto it=vars.constBegin(); it!=vars.constEnd(); ++it)
            env.insert(it.key(), it.value());
        proc.setProcessEnvironment(env);
    }
    proc.startDetached();
}
static void launchTerminal(const QString &script,
                           const QString &envName="", const QString &envValue=""){
    QMap<QString,QString> vars;
    if(!envName.isEmpty()) vars.insert(envName, envValue);
    launchTerminalEnv(script, vars);
}
// Launch a .desktop Exec= line without a shell: tokenise per the Desktop
// Entry spec (double-quoted args, backslash escapes), drop %field codes,
// honour leading VAR=value assignments via env(1). Shell metacharacters in
// an Exec line become literal arguments, never shell syntax.
static void launchDesktopExec(const QString &exec, bool terminal=false){
    QStringList tokens; QString cur; bool inQ=false, has=false;
    for(int i=0;i<exec.size();i++){
        QChar ch=exec[i];
        if(ch=='\\' && i+1<exec.size()){ cur+=exec[++i]; has=true; continue; }
        if(ch=='"'){ inQ=!inQ; has=true; continue; }
        if(!inQ && ch.isSpace()){ if(has){ tokens<<cur; cur.clear(); has=false; } continue; }
        cur+=ch; has=true;
    }
    if(has) tokens<<cur;
    QStringList clean;
    for(QString t: tokens){
        if(QRegularExpression("^%[fFuUdDnNickvm]$").match(t).hasMatch()) continue;
        t.replace("%%","%");
        t.remove(QRegularExpression("%[fFuUdDnNickvm]"));
        if(!t.isEmpty()) clean<<t;
    }
    if(clean.isEmpty()) return;
    int i=0;
    while(i<clean.size() &&
          QRegularExpression("^[A-Za-z_][A-Za-z0-9_]*=").match(clean[i]).hasMatch()) i++;
    QStringList argv;
    if(i>0){
        if(i>=clean.size()) return;
        argv=QStringList{"env"}+clean;
    } else argv=clean;
    if(terminal)  // Terminal=true: run inside a terminal, still argv-only
        launchArgs("qterminal", QStringList{"-e"}+argv);
    else
        launchArgs(argv.first(), argv.mid(1));
}
static QString runOut(const QString &prog, const QStringList &args, int ms=4000){
    QProcess p; p.start(prog,args);
    if(!p.waitForFinished(ms)){ p.kill(); p.waitForFinished(500); return QString(); }
    return QString::fromUtf8(p.readAllStandardOutput());
}
// Kill by command-line match, but only for plain program-name patterns:
// a pattern starting with '-' would be parsed as a pkill option, and regex
// metacharacters could match far more than the intended app.
static void killByMatch(const QString &match){
    if(!QRegularExpression("^[A-Za-z0-9][A-Za-z0-9_./+-]*$").match(match).hasMatch()) return;
    QProcess::execute("pkill", {"-f", match});
}
static void restartPicomNow(){
    QProcess::execute("pkill", {"picom"});
    for(int i=0;i<20;i++){
        if(QProcess::execute("pgrep", {"picom"})!=0) break;
        QThread::msleep(25);
    }
    launchArgs("picom", {"--config", cfgDir()+"/picom.conf", "-b"});
}
static void stopPicom(){ QProcess::execute("pkill", {"picom"}); }
// Apply an xinput property to every device id (ids validated numeric).
static void notify(const QString &title, const QString &body);
static bool xinputAvailable(){ return QFile::exists("/usr/bin/xinput"); }
static bool applyXinputProp(const QString &prop, bool on){
    if(!xinputAvailable()) return false;
    bool any=false;
    for(auto &line: runOut("xinput", {"list","--id-only"}, 2000).split('\n')){
        bool ok; int id=line.trimmed().toInt(&ok);
        if(ok && id>0 &&
           QProcess::execute("xinput", {"set-prop", QString::number(id), prop, on?"1":"0"})==0)
            any=true;
    }
    return any;
}
// Restore touchpad settings saved in cfg at session start. xinput is not
// in the current rootfs, so say so once (only if the user set these)
// instead of pretending the toggles applied.
static void applyTouchpadCfg(bool notifyIfMissing=false){
    bool hasCfg=QFile::exists(cfgDir()+"/tap") || QFile::exists(cfgDir()+"/natscroll");
    if(!xinputAvailable()){
        if(notifyIfMissing && hasCfg)
            notify("Touchpad","Touchpad settings are saved but xinput is not installed, so they cannot be applied yet");
        return;
    }
    applyXinputProp("libinput Tapping Enabled", cfgBool("tap",true));
    applyXinputProp("libinput Natural Scrolling Enabled", cfgBool("natscroll",false));
}
// Display scale saved in cfg, re-applied at session start (xrandr scale
// does not survive a restart on its own).
static QString connectedOutput(){
    for(auto &line: runOut("xrandr",{"--query"},2000).split('\n'))
        if(line.contains(" connected")){
            QString out=line.split(' ').first();
            if(QRegularExpression("^[A-Za-z0-9_.-]+$").match(out).hasMatch()) return out;
        }
    return QString();
}
static bool applyDisplayScale(const QString &sc){
    if(!QStringList({"1","1.25","1.5","2"}).contains(sc)) return false;
    QString out=connectedOutput();
    if(out.isEmpty()) return false;
    QString inv=QString::number(1.0/sc.toDouble(),'f',3);
    return QProcess::execute("xrandr", {"--output",out,"--scale",inv+"x"+inv})==0;
}
static void applySavedDisplayScale(){
    if(!QFile::exists(cfgDir()+"/scale")) return;
    if(!applyDisplayScale(readCfg("scale","1")))
        notify("Display","Saved display scaling could not be applied");
}
static int soundVolCfg(){ return qBound(0,cfgInt("soundVol",80),100); }
// The Customize sound-volume slider: persisted in cfg and applied to the
// default sink with wpctl (paplay is not in the rootfs), so effect sounds
// really get quieter/louder. Re-applied at session start from cfg.
static void applySoundVolume(int v){
    v=qBound(0,v,100);
    writeCfg("soundVol",QString::number(v));
    if(QFile::exists("/usr/bin/wpctl"))
        QProcess::execute("wpctl",{"set-volume","@DEFAULT_AUDIO_SINK@",
                                    QString::number(v)+"%"});
}
static void playSound(const QString &name){
    if(readCfg("sounds","on")!="on") return;
    if(!QRegularExpression("^[a-z0-9_-]+$").match(name).hasMatch()) return;
    int vol=soundVolCfg();
    if(vol<=0) return;
    QString path="/usr/share/ishu/sounds/"+name+".wav";
    if(QFile::exists("/usr/bin/paplay"))
        launchArgs("paplay", {"--volume="+QString::number(vol*65536/100), path});
    else  // aplay has no volume flag; sink volume carries soundVol (above)
        launchArgs("aplay", {"-q", path});
}
static bool wifiAvailable(){ return QFile::exists("/run/iwd") || QFile::exists("/var/run/iwd"); }
static QString wifiShow(){
    if(!wifiAvailable()) return "";
    return runOut("iwctl",{"station","wlan0","show"},700);
}
static void notify(const QString &title, const QString &body){
    launchArgs("ishu-shell", {"notify", title, body});
}
// Firewall truth: ufw presence + the ENABLED flag ufw itself maintains in
// /etc/ufw/ufw.conf (world-readable). Never trust a cached config value.
struct FirewallState { bool available; bool enabled; };
static FirewallState firewallState(){
    if(!QFile::exists("/usr/sbin/ufw") && !QFile::exists("/usr/bin/ufw"))
        return {false,false};
    QFile f("/etc/ufw/ufw.conf");
    if(f.open(QIODevice::ReadOnly)){
        auto m=QRegularExpression("(?m)^ENABLED=(yes|no)").match(QString::fromUtf8(f.readAll()));
        if(m.hasMatch()) return {true, m.captured(1)=="yes"};
    }
    return {true, runOut("systemctl", {"is-active","ufw"}, 1500).trimmed()=="active"};
}


// Bluetooth truth from systemd + rfkill + bluetoothctl. A masked service
// (or no controller) is "unavailable", never a fake On/Off.
struct BtState { bool available; bool on; };
static BtState bluetoothState(){
    QString enabled=runOut("systemctl",{"is-enabled","bluetooth"},1500).trimmed();
    if(enabled=="masked" || enabled=="masked-runtime") return {false,false};
    if(!QFile::exists("/usr/bin/bluetoothctl") && !QFile::exists("/usr/sbin/bluetoothctl"))
        return {false,false};
    bool active=runOut("systemctl",{"is-active","bluetooth"},1500).trimmed()=="active";
    QString show=active? runOut("bluetoothctl",{"show"},1200) : QString();
    if(active && show.contains("No default controller")) return {false,false};
    bool powered=show.contains("Powered: yes");
    // rfkill soft-block means off even if the service is running
    QString rk=QFile::exists("/usr/sbin/rfkill")
        ? runOut("/usr/sbin/rfkill",{"list","bluetooth"},1200) : QString();
    if(rk.contains("Soft blocked: yes")) powered=false;
    return {true, active && (powered || show.isEmpty())};
}
// Try sudo -n first; on failure fall back to a terminal where the user can
// type their password (there is no polkit agent in the rootfs, so pkexec
// would have nobody to prompt). Returns the real state afterwards.
static bool setBluetooth(bool on){
    BtState st=bluetoothState();
    if(!st.available){
        notify("Bluetooth","Bluetooth is unavailable on this device");
        return false;
    }
    if(QFile::exists("/usr/sbin/rfkill"))
        QProcess::execute("/usr/sbin/rfkill",{on?"unblock":"block","bluetooth"});
    int rc=QProcess::execute("sudo",{"-n","systemctl",on?"start":"stop","bluetooth"});
    if(rc==0 && on) QProcess::execute("bluetoothctl",{"power","on"});
    BtState now=bluetoothState();
    if(rc==0 && now.on==on) return on;
    launchTerminal(on? "sudo systemctl start bluetooth && bluetoothctl power on; echo; echo Done. Press Enter.; read"
                     : "sudo systemctl stop bluetooth; echo; echo Done. Press Enter.; read");
    notify("Bluetooth","Enter your password in the terminal, then reopen Control Center to see the result");
    return now.on;
}
// Wi-Fi truth: powered (device) is not the same as connected (station).
struct WifiState { bool available; bool powered; bool connected; };
static WifiState wifiState(){
    if(!wifiAvailable()) return {false,false,false};
    QString dev=runOut("iwctl",{"device","wlan0","show"},1200);
    bool powered=QRegularExpression("Powered\\s+on").match(dev).hasMatch();
    QString st=wifiShow();
    bool connected=st.contains("connected") && !st.contains("disconnected");
    return {true,powered,connected};
}
static bool setWifiPowered(bool on){
    WifiState st=wifiState();
    if(!st.available){ notify("Wi-Fi","Wi-Fi is unavailable on this device"); return false; }
    int rc=QProcess::execute("iwctl",{"device","wlan0","set-property","Powered",on?"on":"off"});
    WifiState now=wifiState();
    if(rc!=0 || now.powered!=on)
        notify("Wi-Fi","Wi-Fi could not be turned "+QString(on?"on":"off"));
    return now.powered;
}
// Plain-text helpers: user data (file names, SSIDs, window titles, package
// output) must never be interpreted as rich text / HTML.
static QLabel* plainLabel(QLabel *l){ l->setTextFormat(Qt::PlainText); return l; }
static void appendPlain(QTextEdit *log, const QString &text){
    if(text.isEmpty()) return;
    log->moveCursor(QTextCursor::End);
    log->insertPlainText(text+"\n");
    log->moveCursor(QTextCursor::End);
}
static bool confirmPlain(QWidget *parent, const QString &title, const QString &body){
    QMessageBox box(parent);
    box.setIcon(QMessageBox::Question);
    box.setWindowTitle(title);
    box.setTextFormat(Qt::PlainText);
    box.setText(body);
    box.setStandardButtons(QMessageBox::Yes|QMessageBox::No);
    box.setDefaultButton(QMessageBox::No);
    return box.exec()==QMessageBox::Yes;
}
static void warnPlain(QWidget *parent, const QString &title, const QString &body){
    QMessageBox box(parent);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(title);
    box.setTextFormat(Qt::PlainText);
    box.setText(body);
    box.exec();
}

// ---------- customization / theme presets ----------
static int barHeightCfg(){ return qBound(28,cfgInt("barHeight",preset()=="frutiger"?40:36),64); }
static int taskbarHeightCfg(){ return qBound(36,cfgInt("barHeight",preset()=="eleven"?52:46),72); }
static int dockIconCfg(){ return qBound(32,cfgInt("dockIcon",48),72); }
static int cornerCfg(){ return qBound(0,cfgInt("cornerRadius",18),32); }
static int fontCfg(){ return qBound(11,cfgInt("fontSize",13),18); }
static double animScale(){ return qBound(0.4,cfgInt("animSpeed",100)/100.0,2.5); }
static int animMs(int ms){ return qMax(40,int(ms/animScale())); }
static double jiggleAmt(){ return qBound(0,cfgInt("jiggle",50),100)/100.0; }
static double glassAlpha(){ return qBound(0.35,1.0-cfgInt("transparency",30)/140.0,1.0); }
static int workspacesCfg(){ return qBound(1,cfgInt("workspaces",4),8); }
static QString obThemeName(){ QString p=preset();
    return p=="frutiger"?"IshuFrutiger":p=="seven"?"IshuSeven":p=="eleven"?"IshuEleven":"Ishu"; }
static void writeOpenboxRc(){
    QString path=homeDir()+"/.config/openbox/rc.xml";
    QFile f(path); QString rc;
    if(f.open(QIODevice::ReadOnly)) rc=QString::fromUtf8(f.readAll());
    if(rc.isEmpty()){ QFile sk("/etc/skel/.config/openbox/rc.xml");
        if(sk.open(QIODevice::ReadOnly)) rc=QString::fromUtf8(sk.readAll()); }
    if(rc.isEmpty()) return;
    QString p=preset();
    bool bottom=(p=="seven"||p=="eleven");
    int top=bottom?0:barHeightCfg(), bot=bottom?taskbarHeightCfg():0;
    rc.replace(QRegularExpression("<theme><name>[^<]*</name>"),
               "<theme><name>"+obThemeName()+"</name>");
    QString layout=readCfg("winButtons",bottom?"right":"left")=="right"?"LIMC":"CIML";
    rc.replace(QRegularExpression("<titleLayout>[^<]*</titleLayout>"),
               "<titleLayout>"+layout+"</titleLayout>");
    rc.replace(QRegularExpression("<margins>.*?</margins>"),
        QString("<margins><top>%1</top><bottom>%2</bottom><left>0</left><right>0</right></margins>").arg(top).arg(bot));
    rc.replace(QRegularExpression("<desktops><number>\\d+</number>"),
        QString("<desktops><number>%1</number>").arg(workspacesCfg()));
    QDir().mkpath(homeDir()+"/.config/openbox");
    QFile o(path); if(o.open(QIODevice::WriteOnly)) o.write(rc.toUtf8());
}
static void writePicomConf(){
    int blur=qBound(0,cfgInt("blurAmt",3),6);
    QString conf=QString(
      "shadow = true;\nshadow-radius = 12;\nshadow-opacity = 0.30;\n"
      "shadow-offset-x = -6;\nshadow-offset-y = -5;\n"
      "shadow-exclude = [ \"window_type = 'dock'\", \"window_type = 'desktop'\", \"name = 'Ishu Bar'\", \"name = 'Ishu Taskbar'\", \"name = 'Ishu Dock'\", \"name = 'Ishu Wallpaper'\" ];\n"
      "fading = true;\nfade-in-step = 0.16;\nfade-out-step = 0.16;\nfade-delta = 5;\n"
      "corner-radius = %1;\n"
      "rounded-corners-exclude = [ \"window_type = 'dock'\", \"window_type = 'desktop'\", \"name = 'Ishu Bar'\", \"name = 'Ishu Taskbar'\", \"name = 'Ishu Dock'\", \"name = 'Ishu Wallpaper'\" ];\n"
      "backend = \"glx\";\nvsync = true;\nmark-wmwin-focused = true;\n"
      "detect-rounded-corners = true;\ndetect-client-opacity = true;\nuse-damage = true;\n"
      "inactive-opacity = 1.0;\nblur-method = \"dual_kawase\";\nblur-strength = %2;\n"
      "blur-background-exclude = [ \"window_type = 'desktop'\", \"window_type = 'normal'\", "
      "\"window_type = 'dialog'\", \"window_type = 'utility'\", \"class_g = 'qterminal'\" ];\n")
      .arg(cornerCfg()).arg(blur);
    QDir().mkpath(cfgDir());
    QFile o(cfgDir()+"/picom.conf"); if(o.open(QIODevice::WriteOnly)) o.write(conf.toUtf8());
    QFile lite(cfgDir()+"/picom-lite.conf");
    if(lite.open(QIODevice::WriteOnly)){
        QString c=conf; c.replace("backend = \"glx\"","backend = \"xrender\"");
        c.replace(QRegularExpression("blur-strength = \\d+"),"blur-strength = 2");
        lite.write(c.toUtf8());
    }
}
static void applyCustomize(bool restartPicom=false){
    writeOpenboxRc(); writePicomConf();
    launchArgs("openbox", {"--reconfigure"});
    if(restartPicom && readCfg("effects","on")=="on") restartPicomNow();
    reloadShell();
}
static void applyPreset(const QString &p){
    writeCfg("preset",p);
    struct D{const char*k,*v;};
    QList<D> base={{"autohide","off"},{"transparency","30"},{"blurAmt","3"},
      {"animSpeed","100"},{"jiggle","55"},{"fontSize","13"},{"clock24","on"},
      {"clockSec","off"},{"batteryPct","on"},{"hotCorners","on"},{"workspaces","4"},
      {"sounds","on"},{"soundVol","80"},{"animations","on"},{"effects","on"}};
    for(auto &d:base) writeCfg(d.k,d.v);
    if(p=="frutiger"){
        writeCfg("theme","light"); writeCfg("accent","teal");
        writeCfg("wallpaper","/usr/share/ishu/wallpaper-frutiger.png");
        writeCfg("barHeight","42"); writeCfg("dockIcon","56"); writeCfg("dockMag","45");
        writeCfg("cornerRadius","24"); writeCfg("winButtons","left");
        writeCfg("transparency","22"); writeCfg("blurAmt","4");
    } else if(p=="seven"){
        writeCfg("theme","dark"); writeCfg("accent","blue");
        writeCfg("wallpaper","/usr/share/ishu/wallpaper-seven.png");
        writeCfg("barHeight","46"); writeCfg("dockIcon","40"); writeCfg("dockMag","0");
        writeCfg("cornerRadius","10"); writeCfg("winButtons","right");
        writeCfg("transparency","26"); writeCfg("jiggle","35");
    } else if(p=="eleven"){
        writeCfg("theme","dark"); writeCfg("accent","blue");
        writeCfg("wallpaper","/usr/share/ishu/wallpaper-eleven.png");
        writeCfg("barHeight","54"); writeCfg("dockIcon","38"); writeCfg("dockMag","0");
        writeCfg("cornerRadius","16"); writeCfg("winButtons","right");
        writeCfg("transparency","34"); writeCfg("jiggle","45");
    } else {
        writeCfg("theme","dark"); writeCfg("accent","blue"); writeCfg("wallpaper","");
        writeCfg("barHeight","36"); writeCfg("dockIcon","48"); writeCfg("dockMag","55");
        writeCfg("cornerRadius","18"); writeCfg("winButtons","left");
    }
    applyCustomize(true);
}
static QString clockText(bool withDate){
    bool h24=cfgBool("clock24",true), sec=cfgBool("clockSec",false);
    QString fmt=h24?(sec?"HH:mm:ss":"HH:mm"):(sec?"h:mm:ss AP":"h:mm AP");
    QString t=QDateTime::currentDateTime().toString(fmt);
    if(withDate) t=QDateTime::currentDateTime().toString("ddd d MMM  ")+t;
    return t;
}

// ---------- theme ----------
struct Pal { QColor fg, mut, acc; bool dark; };
static QColor accentColor(){ QString a=readCfg("accent","blue");
    if(a=="purple") return QColor(191,90,242); if(a=="pink") return QColor(255,55,95);
    if(a=="orange") return QColor(255,159,10); if(a=="green") return QColor(48,209,88);
    if(a=="teal") return QColor(90,200,250); return QColor(10,132,255); }
static QString accentHex(){ return accentColor().name(); }
static Pal pal(){ bool d=darkMode();
    if(preset()=="frutiger") return {QColor(4,48,72),QColor(38,104,128),accentColor(),false};
    return {d?QColor(245,245,247):QColor(28,28,34),
    d?QColor(168,168,179):QColor(92,92,102), accentColor(), d}; }
static QString styleSheet(){
    Pal p=pal();
    QString fg=p.dark?"#f5f5f7":"#1c1c22", mut=p.dark?"#a8a8b3":"#5c5c66";
    QString card=p.dark?"rgba(255,255,255,16)":"rgba(255,255,255,150)";
    QString cardH=p.dark?"rgba(255,255,255,30)":"rgba(255,255,255,210)";
    QString field=p.dark?"rgba(255,255,255,20)":"rgba(0,0,0,14)";
    QString win=p.dark?"rgba(30,30,40,238)":"rgba(246,246,250,242)";
    return QString(
      "*{font-family:'Inter','DejaVu Sans',sans-serif;font-size:"+QString::number(fontCfg())+"px;color:%1;}"
      "QWidget{background:transparent;}"
      "QWidget#window{background:%6;}"
      "QLabel{background:transparent;} QLabel#muted{color:%2;background:transparent;}"
      "QLabel#title{font-size:19px;font-weight:700;background:transparent;}"
      "QLabel#bigtitle{font-size:27px;font-weight:800;background:transparent;}"
      "QWidget#card{background:%3;border:1px solid %7;border-radius:"+QString::number(cornerCfg())+"px;}"
      "QWidget#card:hover{background:%4;}"
      "QPushButton{background:%3;border:1px solid %7;border-radius:12px;padding:7px 14px;}"
      "QPushButton:hover{background:%4;} QPushButton:pressed{background:rgba(10,132,255,90);}"
      "QPushButton:disabled{color:%2;}"
      "QPushButton#primary{background:%9;color:white;font-weight:600;border:none;}"
      "QPushButton#primary:hover{background:#3395ff;}"
      "QPushButton#danger{background:rgba(255,69,58,200);color:white;font-weight:600;border:none;}"
      "QPushButton#side{text-align:left;padding:9px 12px;border-radius:11px;background:transparent;border:none;}"
      "QPushButton#side:hover{background:%3;}"
      "QPushButton#side[sel=true]{background:%9;color:white;font-weight:600;}"
      "QPushButton#barbtn{background:transparent;padding:3px 9px;border-radius:8px;border:none;font-weight:600;}"
      "QPushButton#barbtn:hover{background:%3;}"
      "QPushButton#tile{background:%3;border:1px solid %7;border-radius:"+QString::number(qMax(8,cornerCfg()-2))+"px;padding:12px;}"
      "QPushButton#tile:hover{background:%4;}"
      "QLineEdit{background:%5;border:1px solid %7;border-radius:13px;padding:9px 14px;selection-background-color:%9;}"
      "QLineEdit:focus{border:1px solid rgba(10,132,255,180);}"
      "QListWidget{background:transparent;border:none;outline:none;}"
      "QListWidget::item{padding:8px 10px;border-radius:11px;background:transparent;}"
      "QListWidget::item:hover{background:%3;}"
      "QListWidget::item:selected{background:%9;color:white;}"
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
      "QSlider::sub-page:horizontal{height:6px;border-radius:3px;background:%9;}"
      "QSlider::handle:horizontal{width:18px;height:18px;margin:-6px 0;border-radius:9px;background:white;border:1px solid rgba(0,0,0,40);}"
      "QTextEdit{background:%5;border:none;border-radius:14px;padding:10px;}"
      "QComboBox{background:%5;border:1px solid %7;border-radius:12px;padding:8px 12px;}"
      "QComboBox QAbstractItemView{background:%6;border-radius:12px;selection-background-color:%9;}"
      "QMenu{background:%6;border:1px solid %7;border-radius:"+QString::number(qMax(8,cornerCfg()-4))+"px;padding:6px;}"
      "QMenu::item{padding:7px 22px 7px 12px;border-radius:9px;background:transparent;}"
      "QMenu::item:selected{background:%9;color:white;}"
      "QToolTip{background:%6;color:%1;border:1px solid %7;border-radius:10px;padding:6px 10px;}"
      "QPushButton:focus{border:1px solid %9;outline:none;}"
      "QPushButton:pressed{background:rgba(128,128,140,70);}"
      "QLineEdit:disabled,QComboBox:disabled{color:%2;}"
      "QProgressBar{background:%5;border:none;border-radius:7px;text-align:center;height:14px;}"
      "QProgressBar::chunk{background:%9;border-radius:7px;}"
      "QCheckBox::indicator{width:18px;height:18px;border-radius:6px;border:1px solid %7;background:%5;}"
      "QCheckBox::indicator:checked{background:%9;}"
    ).arg(fg,mut,card,cardH,field,win,
          p.dark?"rgba(255,255,255,26)":"rgba(0,0,0,18)",
          p.dark?"rgba(255,255,255,55)":"rgba(0,0,0,60)", accentHex());
}
static void applyStyle(QWidget *w){
    w->setStyleSheet(styleSheet());
    // Every label / log under this window renders plain text only, so
    // user-controlled strings can never inject rich text. Labels created
    // later with user data set PlainText explicitly at creation.
    if(auto *self=qobject_cast<QLabel*>(w)) self->setTextFormat(Qt::PlainText);
    for(auto *l: w->findChildren<QLabel*>()) l->setTextFormat(Qt::PlainText);
    for(auto *t: w->findChildren<QTextEdit*>()) t->setAcceptRichText(false);
}

// liquid-glass panel painting (theme-aware, cached gradients only, cheap)
static void paintGlass(QPainter &p, const QRectF &r, qreal radius, bool strong=false){
    Pal pl=pal(); QString pre=preset();
    double ga=glassAlpha();
    auto A=[&](int a){ return int(qBound(0.0,a*ga*(strong?1.12:1.0),255.0)); };
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath path; path.addRoundedRect(r, radius, radius);
    QLinearGradient g(r.topLeft(), r.bottomLeft());
    if(pre=="frutiger"){
        g.setColorAt(0, QColor(225,250,255, A(235)));
        g.setColorAt(0.45, QColor(160,230,250, A(215)));
        g.setColorAt(1, QColor(90,200,235, A(225)));
    } else if(pre=="seven"){
        g.setColorAt(0, QColor(70,120,165, A(215)));
        g.setColorAt(0.5, QColor(28,62,105, A(205)));
        g.setColorAt(1, QColor(14,38,72, A(220)));
    } else if(pre=="eleven"){
        if(pl.dark){ g.setColorAt(0,QColor(52,56,72,A(228))); g.setColorAt(1,QColor(32,34,46,A(232))); }
        else { g.setColorAt(0,QColor(252,252,255,A(235))); g.setColorAt(1,QColor(238,242,250,A(238))); }
    } else if(pl.dark){
        g.setColorAt(0, QColor(58,58,74, A(strong?225:185)));
        g.setColorAt(0.5, QColor(34,34,46, A(strong?225:175)));
        g.setColorAt(1, QColor(24,24,34, A(strong?230:185)));
    } else {
        g.setColorAt(0, QColor(255,255,255, A(strong?235:205)));
        g.setColorAt(0.5, QColor(248,248,252, A(strong?235:195)));
        g.setColorAt(1, QColor(236,238,246, A(strong?240:205)));
    }
    p.fillPath(path, g);
    // glossy specular highlight (stronger for Frutiger Aero / Aero Seven)
    double gloss = pre=="frutiger"?0.55: pre=="seven"?0.5:0.45;
    QPainterPath hl; hl.addRoundedRect(r.adjusted(1,1,-1,-r.height()*(1-gloss)), radius, radius);
    QLinearGradient hg(r.topLeft(), QPointF(r.left(), r.top()+r.height()*gloss));
    int ha = pre=="frutiger"?150: pre=="seven"?110: (pl.dark?42:90);
    hg.setColorAt(0, QColor(255,255,255, ha));
    hg.setColorAt(1, QColor(255,255,255,0));
    p.save(); p.setClipPath(path); p.fillPath(hl, hg); p.restore();
    p.setPen(QPen(pre=="frutiger"?QColor(255,255,255,220):
                  pl.dark?QColor(255,255,255,52):QColor(255,255,255,190), 1));
    p.setBrush(Qt::NoBrush); p.drawPath(path);
    p.setPen(QPen(pl.dark?QColor(0,0,0,70):QColor(0,0,0,26), 1));
    QPainterPath outer; outer.addRoundedRect(r.adjusted(-0.5,-0.5,0.5,0.5), radius+0.5, radius+0.5);
    p.drawPath(outer);
}

// ---------- animations: fast spring / jiggly, interruptible ----------
static QEasingCurve springCurve(){
    QEasingCurve c(QEasingCurve::OutBack);
    c.setOvershoot(1.2+jiggleAmt()*2.2); // jiggly but settles fast
    return c;
}
static void animateIn(QWidget *w, int dy=14, int ms=260){
    if(!animOn()) return;
    ms=animMs(ms);
    QRect end=w->geometry();
    w->setWindowOpacity(0.0);
    w->move(end.x(), end.y()+dy);
    auto *grp=new QParallelAnimationGroup(w);
    auto *a1=new QPropertyAnimation(w,"windowOpacity",grp);
    a1->setDuration(ms); a1->setStartValue(0.0); a1->setEndValue(1.0);
    a1->setEasingCurve(QEasingCurve::OutCubic);
    auto *a2=new QPropertyAnimation(w,"geometry",grp);
    a2->setDuration(ms); a2->setStartValue(QRect(end.x(),end.y()+dy,end.width(),end.height()));
    a2->setEndValue(end);
    a2->setEasingCurve(jiggleAmt()>0.05?springCurve():QEasingCurve(QEasingCurve::OutCubic));
    grp->start(QAbstractAnimation::DeleteWhenStopped);
}
static void animatePop(QWidget *w, int ms=240){
    if(!animOn()) return;
    ms=animMs(ms);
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
    a2->setEasingCurve(springCurve());
    grp->start(QAbstractAnimation::DeleteWhenStopped);
}
static void animateOutClose(QWidget *w, int ms=170){
    if(!animOn()){ w->close(); return; }
    ms=animMs(ms);
    auto *a=new QPropertyAnimation(w,"windowOpacity",w);
    a->setDuration(ms); a->setStartValue(w->windowOpacity()); a->setEndValue(0.0);
    a->setEasingCurve(QEasingCurve::InCubic);
    QObject::connect(a,&QPropertyAnimation::finished,w,[w]{ w->close(); });
    a->start(QAbstractAnimation::DeleteWhenStopped);
}
static void placeWindow(QWidget *w){
    auto scr=QApplication::primaryScreen()->geometry();
    QString pre=preset();
    int top=(pre=="seven"||pre=="eleven")?10:barHeightCfg()+8;
    int bottom=(pre=="seven"||pre=="eleven")?taskbarHeightCfg()+10:104;
    int maxH=scr.height()-top-bottom+60, maxW=scr.width()-32;
    if(w->height()>maxH || w->width()>maxW)
        w->resize(qMin(w->width(),maxW), qMin(w->height(),maxH));
    int x=qMax(8,(scr.width()-w->width())/2);
    int y=qBound(top,(scr.height()-bottom-w->height())/2+top/2,
                 qMax(top,scr.height()-bottom-w->height()));
    w->move(x,y);
}
static void fadeContent(QWidget *w){
    if(!animOn() || !w) return;
    w->setWindowOpacity(1.0);
}

// ---------- apps ----------
struct App { QString name, exec, icon, match; bool terminal=false; };
static QList<App> pinnedApps(){
    return {
      {"Ishu Files","ishu-shell files","/usr/share/ishu/icons/files.png","ishu-shell files",false},
      {"Ishu Apps","ishu-shell apps","/usr/share/ishu/icons/apps.png","ishu-shell apps",false},
      {"Ishu Store","ishu-shell store","/usr/share/ishu/icons/store.png","ishu-shell store",false},
      {"Ishu Notes","ishu-shell notes","/usr/share/ishu/icons/notes.png","ishu-shell notes",false},
      {"Ishu Terminal","qterminal","/usr/share/ishu/icons/terminal.png","qterminal",false},
      {"Ishu Settings","ishu-shell settings","/usr/share/ishu/icons/settings.png","ishu-shell settings",false},
    };
}
// Scan every XDG applications dir in precedence order (user first, so a
// user entry overrides the system one with the same desktop-file id, and
// a user Hidden=true entry hides the system app). Flatpak exports are
// included so Store-installed Flatpaks actually appear in the launcher.
static QList<App> desktopApps(){
    static QList<App> cache; static qint64 cacheStamp=-2;
    QStringList dirs={homeDir()+"/.local/share/applications",
                      homeDir()+"/.local/share/flatpak/exports/share/applications",
                      "/var/lib/flatpak/exports/share/applications",
                      "/usr/share/applications"};
    qint64 stamp=0;
    for(auto &d: dirs)
        stamp=qMax(stamp, QFileInfo(d).lastModified().toSecsSinceEpoch());
    if(!cache.isEmpty() && stamp==cacheStamp) return cache;
    QList<App> out; QSet<QString> seenIds;
    for(auto &dirPath: dirs){
        QDir d(dirPath);
        for(auto &fn : d.entryList({"*.desktop"}, QDir::Files)){
            if(seenIds.contains(fn)) continue;  // higher-precedence entry wins
            seenIds.insert(fn);
            QFile f(d.filePath(fn)); if(!f.open(QIODevice::ReadOnly)) continue;
            QString name,exec,icon,tryExec,type;
            bool nodisp=false, hidden=false, terminal=false, inEntry=false;
            for(auto &line : QString::fromUtf8(f.readAll()).split('\n')){
                if(line.startsWith('[')) inEntry=(line.trimmed()=="[Desktop Entry]");
                if(!inEntry) continue;
                if(line.startsWith("Name=")&&name.isEmpty()) name=line.mid(5).trimmed();
                else if(line.startsWith("Exec=")) exec=line.mid(5).trimmed();
                else if(line.startsWith("Icon=")) icon=line.mid(5).trimmed();
                else if(line.startsWith("TryExec=")) tryExec=line.mid(8).trimmed();
                else if(line.startsWith("Type=")) type=line.mid(5).trimmed();
                else if(line.startsWith("NoDisplay=true")) nodisp=true;
                else if(line.startsWith("Hidden=true")) hidden=true;
                else if(line.startsWith("Terminal=true")) terminal=true;
            }
            if(hidden || nodisp) continue;
            if(!type.isEmpty() && type!="Application") continue;
            if(name=="Install Ishu OS"){
                QFile cf("/proc/cmdline"); QString cl;
                if(cf.open(QIODevice::ReadOnly)) cl=QString(cf.readAll());
                if(!cl.contains("ishu.installer")) continue;
            }
            if(!tryExec.isEmpty()){
                bool found=tryExec.contains('/')
                    ? QFileInfo(tryExec).isExecutable()
                    : (QFileInfo("/usr/bin/"+tryExec).isExecutable() ||
                       QFileInfo("/usr/local/bin/"+tryExec).isExecutable() ||
                       QFileInfo("/bin/"+tryExec).isExecutable());
                if(!found) continue;
            }
            if(name.startsWith("mpv")) name="Ishu Player";
            if(name.toLower().contains("qterminal")){
                if(name.toLower().contains("drop")) continue;
                name="Ishu Terminal";
            }
            if(!name.isEmpty() && !exec.isEmpty())
                out.append({name,exec,icon,exec.split(' ').first(),terminal});
        }
    }
    std::sort(out.begin(),out.end(),[](const App&a,const App&b){return a.name.toLower()<b.name.toLower();});
    QList<App> dedup; QSet<QString> seen;
    for(auto &a:out){ if(seen.contains(a.name)) continue; seen.insert(a.name); dedup.append(a); }
    out=dedup;
    cache=out; cacheStamp=stamp; return out;
}
static QPixmap iconPixmap(const QString &icon, int sz){
    static QHash<QString,QPixmap> cache;
    QString key=icon+"@"+QString::number(sz);
    auto it=cache.find(key); if(it!=cache.end()) return it.value();
    QPixmap pm;
    if(icon.startsWith('/') && QFile::exists(icon)) pm=QIcon(icon).pixmap(sz,sz);
    else { QIcon ic=QIcon::fromTheme(icon);
        pm=!ic.isNull()? ic.pixmap(sz,sz) : QIcon("/usr/share/ishu/icons/apps.png").pixmap(sz,sz); }
    if(cache.size()>600) cache.clear();
    cache.insert(key,pm); return pm;
}
// pre-scaled blurred wallpaper cache: scaled ONCE per size, never per paint
static QPixmap blurredWallpaperScaled(const QSize &sz){
    static QPixmap cache; static QSize cacheSz; static QString cachePath;
    QString path=wallpaperBlurPath();
    if(cache.isNull() || cacheSz!=sz || cachePath!=path){
        QPixmap wp(path);
        cache=wp.isNull()? QPixmap() : wp.scaled(sz,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
        cacheSz=sz; cachePath=path;
    }
    return cache;
}
static QSet<QString> runningCmdlines(){
    QSet<QString> out; QDir proc("/proc");
    for(auto &e : proc.entryList(QDir::Dirs|QDir::NoDotAndDotDot)){
        bool ok; int pid=e.toInt(&ok); if(!ok || pid==(int)getpid()) continue;
        QFile f("/proc/"+e+"/cmdline"); if(!f.open(QIODevice::ReadOnly)) continue;
        QString c=QString::fromUtf8(f.readAll()).replace('\0',' ');
        if(c.contains("ishu-shell desktop")||c.contains("ishu-shell dock")||c.contains("ishu-shell bar")) continue;
        out.insert(c);
    }
    return out;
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
        if(!cur.isNull()) cur=cur.scaled(size(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
        show(); setWindowType(this,"_NET_WM_WINDOW_TYPE_DESKTOP");
    }
    void crossfade(){
        QPixmap raw; raw.load(wallpaperPath());
        if(raw.isNull()){ update(); return; }
        QPixmap np=raw.scaled(size(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
        if(np.cacheKey()==cur.cacheKey()){ update(); return; }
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
            p.drawPixmap(0,0,pm); // pre-scaled once, zero scaling per frame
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
        setWindowFlags(Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::Tool|Qt::X11BypassWindowManagerHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setMouseTracking(true);
        apps=pinnedApps();
        scales.fill(1.0, apps.size()+1);
        targets.fill(1.0, apps.size()+1);
        vels.fill(0, apps.size()+1);
        bounce.fill(0, apps.size()+1);
        baseIcon=dockIconCfg(); slotW=baseIcon+16;
        int w=(apps.size()+1)*slotW+52;
        resize(w,baseIcon+46);
        auto g=QApplication::primaryScreen()->geometry();
        homeY=g.height()-height()-6;
        move((g.width()-width())/2, homeY);
        show(); raise();
        refreshRunning();
        animTimer=new QTimer(this); animTimer->setInterval(16);
        animTimer->setTimerType(Qt::PreciseTimer);
        connect(animTimer,&QTimer::timeout,this,[this]{ step(); });
        tick=0;
        auto *rt=new QTimer(this);
        connect(rt,&QTimer::timeout,this,[this]{ refreshRunning(); });
        rt->start(4000);
        if(cfgBool("autohide",false))
            QTimer::singleShot(1600,this,[this]{ if(hoverX<0) slideTo(QApplication::primaryScreen()->geometry().height()-7); });
        QString hov=qEnvironmentVariable("ISHU_HOVER");
        if(!hov.isEmpty()){ hoverX=hov.toInt(); }
    }
    int slotX(int i) const { return 16+i*slotW+(i==(int)apps.size()?18:0); }
    void step(){
        // spring physics: jiggly overshoot, fast settle, 60fps timer only while moving
        bool dirty=false;
        double mag=cfgInt("dockMag",55)/100.0;
        double stiff=0.30*animScale();
        double damp=0.78-jiggleAmt()*0.16; // more jiggle = less damping
        for(int i=0;i<scales.size();i++){
            double tgt=1.0;
            if(hoverX>=0 && mag>0){
                double dist=qAbs(hoverX-(slotX(i)+baseIcon/2));
                tgt=1.0+qMax(0.0,mag-dist/(slotW*2.6));
            }
            targets[i]=tgt;
            vels[i]=(vels[i]+(tgt-scales[i])*stiff)*damp;
            scales[i]+=vels[i];
            if(qAbs(vels[i])>0.0015||qAbs(tgt-scales[i])>0.003) dirty=true;
            else { scales[i]=tgt; vels[i]=0; }
            if(bounce[i]>0){ bounce[i]-=0.05*animScale(); dirty=true; }
        }
        if(dirty) update();
        else if(hoverX<0 && animTimer) animTimer->stop(); // idle dock = zero CPU
    }
    void kick(){ if(animTimer && !animTimer->isActive()) animTimer->start(); }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        QRectF pill(4,28,width()-8,height()-34);
        // soft shadow
        p.setBrush(QColor(0,0,0,70)); p.setPen(Qt::NoPen);
        int rad=qMin(cornerCfg()+6,int(pill.height()/2));
        p.drawRoundedRect(pill.adjusted(0,3,0,5),rad,rad);
        paintGlass(p,pill,rad);
        Pal pl=pal();
        for(int i=0;i<=apps.size();i++){
            bool trash=(i==apps.size());
            QString icon=trash?"/usr/share/ishu/icons/trash.png":apps[i].icon;
            int sz=int(baseIcon*scales[i]);
            int cx=slotX(i)+baseIcon/2;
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
                p.drawLine(slotX(i)+slotW-4,40,slotX(i)+slotW-4,height()-20);
            }
        }
        // tooltip
        if(hoverIdx>=0){
            QString name=hoverIdx==apps.size()?"Trash":apps[hoverIdx].name;
            QFont f("Inter"); f.setPixelSize(12); f.setWeight(QFont::DemiBold); p.setFont(f);
            int tw=p.fontMetrics().horizontalAdvance(name)+22;
            int cx=slotX(hoverIdx)+baseIcon/2;
            QRectF tip(qBound(2,cx-tw/2,width()-tw-2),0,tw,24);
            paintGlass(p,tip,12,true);
            p.setPen(pl.fg);
            p.drawText(tip,Qt::AlignCenter,name);
        }
    }
    int idxAt(int x) const {
        for(int i=0;i<=apps.size();i++)
            if(x>=slotX(i)-6 && x<slotX(i)+slotW+2) return i;
        return -1;
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        hoverX=e->position().x(); int ni=idxAt(hoverX);
        if(ni!=hoverIdx){ hoverIdx=ni; update(); }
        kick();
    }
    void leaveEvent(QEvent*) override { hoverX=-1; hoverIdx=-1; kick(); update();
        if(cfgBool("autohide",false))
            QTimer::singleShot(650,this,[this]{ if(hoverX<0) slideTo(QApplication::primaryScreen()->geometry().height()-7); });
    }
    void enterEvent(QEnterEvent*) override { if(y()!=homeY) slideTo(homeY); }
    void slideTo(int ty){
        auto *a=new QPropertyAnimation(this,"geometry",this);
        a->setDuration(animMs(240));
        a->setStartValue(geometry());
        a->setEndValue(QRect(x(),ty,width(),height()));
        a->setEasingCurve(springCurve());
        a->start(QAbstractAnimation::DeleteWhenStopped);
    }
    void mousePressEvent(QMouseEvent *e) override {
        int idx=idxAt(int(e->position().x()));
        if(idx<0) return;
        if(e->button()==Qt::RightButton){ contextMenu(idx,e->globalPosition().toPoint()); return; }
        bounce[idx]=1.0; kick(); playSound("pop");
        if(idx==apps.size()) launchArgs("ishu-shell", {"files","trash"});
        else launchDesktopExec(apps[idx].exec, apps[idx].terminal);
    }
    void contextMenu(int idx, QPoint pos){
        QMenu m; applyStyle(&m);
        QString name=idx==apps.size()?"Trash":apps[idx].name;
        QAction *open=m.addAction("Open "+name);
        QAction *quit=nullptr;
        if(idx<apps.size() && idx<running.size() && running[idx])
            quit=m.addAction("Quit "+name);
        QAction *sel=m.exec(pos);
        if(sel==open){ bounce[idx]=1.0;
            if(idx==apps.size()) launchArgs("ishu-shell", {"files","trash"});
            else launchDesktopExec(apps[idx].exec, apps[idx].terminal); }
        else if(quit && sel==quit) killByMatch(apps[idx].match);
        refreshRunning(); update();
    }
    void refreshRunning(){ auto cmds=runningCmdlines(); QList<bool> nr;
        for(auto &a:apps){ bool r=false; for(auto &c:cmds) if(c.contains(a.match)){ r=true; break; } nr.append(r); }
        if(nr!=running){ running=nr; update(); } }
private:
    QList<App> apps; QList<bool> running;
    QVector<double> scales, targets, bounce, vels;
    int hoverX=-1, hoverIdx=-1, tick, baseIcon=48, slotW=64, homeY=0;
    QTimer *animTimer=nullptr;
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
        move(g.width()-width()-16, (preset()=="seven"||preset()=="eleven")? g.height()-taskbarHeightCfg()-height()-14 : barHeightCfg()+10);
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

// ---------- clipboard history store ----------
// File is owner-only (0600 in a 0700 dir), entries expire after 24h, and
// obvious secrets (private keys, password=/token= style text) are never
// recorded. Record format: "<epoch>\n<text>" joined by the separator;
// legacy records without an epoch use the file mtime for expiry.
static QString clipPath(){ return homeDir()+"/.cache/ishu/clipboard.txt"; }
static bool clipLooksSensitive(const QString &txt){
    if(txt.contains("PRIVATE KEY-----")) return true;
    if(QRegularExpression("(?i)(password|passwd|secret|api[_-]?key|access[_-]?token)\\s*[:=]")
           .match(txt).hasMatch()) return true;
    return false;
}
struct ClipItem { qint64 ts; QString text; };
static QList<ClipItem> readClipItems(){
    QList<ClipItem> out;
    QFile f(clipPath());
    if(!f.open(QIODevice::ReadOnly)) return out;
    qint64 legacyTs=QFileInfo(clipPath()).lastModified().toSecsSinceEpoch();
    qint64 cutoff=QDateTime::currentSecsSinceEpoch()-24*3600;
    for(auto &rec: QString::fromUtf8(f.readAll()).split("\n---ISHU---\n",Qt::SkipEmptyParts)){
        int nl=rec.indexOf('\n');
        bool ok=false; qint64 ts=nl>0? rec.left(nl).trimmed().toLongLong(&ok) : 0;
        ClipItem it{ok?ts:legacyTs, ok?rec.mid(nl+1):rec};
        if(it.ts>=cutoff && !it.text.trimmed().isEmpty()) out.append(it);
    }
    return out;
}
static void writeClipItems(const QList<ClipItem> &items){
    QDir().mkpath(homeDir()+"/.cache/ishu");
    QFile::setPermissions(homeDir()+"/.cache/ishu",
        QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
    QStringList recs;
    for(auto &it: items) recs.append(QString::number(it.ts)+"\n"+it.text);
    QFile o(clipPath());
    if(o.open(QIODevice::WriteOnly|QIODevice::Truncate)){
        o.write(recs.join("\n---ISHU---\n").toUtf8());
        o.close();
        QFile::setPermissions(clipPath(), QFile::ReadOwner|QFile::WriteOwner);
    }
}

// ---------- Bar + menus + Control Center ----------
class Bar : public QWidget {
public:
    Bar(){
        setWindowTitle("Ishu Bar");
        // Bypass WM: no placement/margin can push the bar off the top edge.
        setWindowFlags(Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::Tool|Qt::X11BypassWindowManagerHint);
        setAttribute(Qt::WA_TranslucentBackground);
        auto g=QApplication::primaryScreen()->geometry();
        setGeometry(0,0,g.width(),barHeightCfg());   // FLUSH y=0, edge to edge
        auto *lay=new QHBoxLayout(this);
        lay->setContentsMargins(12,2,12,2); lay->setSpacing(6);
        auto *logo=new QPushButton(); logo->setObjectName("barbtn");
        logo->setIcon(QIcon(darkMode()?"/usr/share/ishu/icons/logo.png":"/usr/share/ishu/icons/logo-dark.png")); logo->setIconSize({22,22}); logo->setFixedSize(36,30);
        logo->setToolTip("Ishu OS");
        connect(logo,&QPushButton::clicked,this,[this,logo]{ togglePopup(logo,"menu"); });
        appLbl=new QLabel("Ishu Desktop");
        appLbl->setStyleSheet("font-weight:700;background:transparent;padding:0 6px;");
        lay->addWidget(logo); lay->addWidget(appLbl);
        // workspace pills
        lay->addSpacing(10);
        for(int i=0;i<workspacesCfg();i++){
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
        applyStyle(this); show(); raise();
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
        if(clipLooksSensitive(txt)) return;
        QList<ClipItem> items=readClipItems();
        items.erase(std::remove_if(items.begin(),items.end(),
            [&](const ClipItem&it){ return it.text==txt; }), items.end());
        items.prepend({QDateTime::currentSecsSinceEpoch(), txt});
        while(items.size()>20) items.removeLast();
        writeClipItems(items);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        Pal pl=pal(); QString pre=preset();
        QLinearGradient g(0,0,0,height());
        double ga=glassAlpha();
        auto A=[&](int a){ return int(a*qMax(ga,0.72)); }; // bar stays readable
        if(pre=="frutiger"){
            g.setColorAt(0,QColor(240,253,255,A(242)));
            g.setColorAt(0.5,QColor(170,235,252,A(232)));
            g.setColorAt(1,QColor(105,205,240,A(238)));
        } else if(pl.dark){ g.setColorAt(0,QColor(54,54,72,A(222))); g.setColorAt(1,QColor(30,30,44,A(216))); }
        else { g.setColorAt(0,QColor(255,255,255,A(232))); g.setColorAt(1,QColor(240,242,250,A(224))); }
        p.fillRect(rect(),g); // full rect from y=0, no gap, no floating pill
        // glossy top sheen inside the bar (not a gap line)
        QLinearGradient sheen(0,0,0,height()/2);
        sheen.setColorAt(0,QColor(255,255,255,pre=="frutiger"?120:(pl.dark?26:80)));
        sheen.setColorAt(1,QColor(255,255,255,0));
        p.fillRect(QRect(0,0,width(),height()/2),sheen);
        p.setPen(pl.dark?QColor(0,0,0,110):QColor(0,0,0,40));
        p.drawLine(0,height()-1,width(),height()-1);
    }
    int tickN=0;
    QString lastClock,lastApp; int lastDesk=-1;
    void tick(){
        raise();
        QString clk=clockText(true);
        if(clk!=lastClock){ lastClock=clk; clockLbl->setText(clk); }
        QString an=activeAppName();
        if(an!=lastApp){ lastApp=an; appLbl->setText(an); }
        int cd=currentDesktop();
        if(cd!=lastDesk){ lastDesk=cd;
            for(int i=0;i<wsBtns.size();i++)
                wsBtns[i]->setStyleSheet(i==cd
                    ? "background:"+accentHex()+";color:white;border-radius:8px;padding:3px 0;font-weight:700;border:none;"
                    : "");
        }
        if(tickN++%20!=0) return;
        QString s;
        QString iw=wifiShow();
        if(iw.contains("connected")) s+="Wi-Fi   ";
        if(cfgBool("batteryPct",true)){
            QDir ps("/sys/class/power_supply");
            for(auto &e: ps.entryList(QDir::Dirs|QDir::NoDotAndDotDot)){
                if(!e.startsWith("BAT")) continue;
                QFile f(ps.filePath(e+"/capacity"));
                if(f.open(QIODevice::ReadOnly)){ s+="▰ "+QString(f.readAll()).trimmed()+"%"; break; }
            }
        }
        statusLbl->setText(s);
    }
    QWidget* makePopup(QPushButton *anchor, int w, int h, bool rightAlign){
        auto *pop=new QWidget(nullptr, Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::Tool);
        pop->setAttribute(Qt::WA_TranslucentBackground);
        pop->setAttribute(Qt::WA_DeleteOnClose); setWindowType(pop,"_NET_WM_WINDOW_TYPE_POPUP_MENU");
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
        animatePop(pop,200);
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
        return toggleTileChecked(label,on,true,"","",
            [fn](bool s){ fn(s); return s; });
    }
    // fn returns the state actually in effect; the tile snaps back if the
    // change did not happen (no silent fake On/Off). onText/offText give a
    // truthful status line instead of a bare On/Off.
    QPushButton* toggleTileChecked(const QString &label, bool on, bool enabled,
                                   const QString &onText, const QString &offText,
                                   std::function<bool(bool)> fn){
        auto *b=new QPushButton();
        b->setCheckable(true); b->setChecked(on); b->setEnabled(enabled);
        b->setFixedHeight(62);
        auto paint=[b,label,onText,offText](bool state){
            QString sub=state? (onText.isEmpty()?"On":onText)
                              : (offText.isEmpty()?"Off":offText);
            b->setText((state?"●  ":"○  ")+label+"\n"+sub);
            b->setStyleSheet(state
              ? "background:"+accentHex()+";color:white;border:none;border-radius:16px;font-weight:700;text-align:left;padding:10px 14px;"
              : "background:rgba(128,128,140,60);border:none;border-radius:16px;font-weight:600;text-align:left;padding:10px 14px;");
        };
        paint(on);
        connect(b,&QPushButton::toggled,b,[b,paint,fn](bool s){
            bool actual=fn(s);
            if(actual!=s){ b->blockSignals(true); b->setChecked(actual); b->blockSignals(false); }
            paint(actual);
        });
        return b;
    }
    void showControl(QPushButton *anchor){
        auto *panel=makePopup(anchor,330,404,true);
        auto *lay=new QVBoxLayout(panel); lay->setContentsMargins(18,16,18,16); lay->setSpacing(10);
        auto *t=new QLabel("Control Center"); t->setObjectName("title"); lay->addWidget(t);
        WifiState wifi=wifiState();
        BtState bt=bluetoothState();
        auto *grid=new QGridLayout(); grid->setSpacing(10);
        grid->addWidget(toggleTileChecked(
            wifi.available?"Wi-Fi":"Wi-Fi (unavailable)", wifi.powered, wifi.available,
            wifi.connected?"Connected":"On, not connected", "Off",
            [](bool on){ return setWifiPowered(on); }),0,0);
        grid->addWidget(toggleTileChecked(
            bt.available?"Bluetooth":"Bluetooth (unavailable)", bt.on, bt.available,
            "On","Off",
            [](bool on){ return setBluetooth(on); }),0,1);
        grid->addWidget(toggleTile("Dark Mode",darkMode(),[](bool on){ setDark(on); }),1,0);
        grid->addWidget(toggleTile("Effects",effectsOn(),[](bool on){
            writeCfg("effects",on?"on":"off");
            if(on) restartPicomNow(); else stopPicom();
        }),1,1);
        lay->addLayout(grid);
        auto sliderRow=[&](const QString &name, int val, std::function<void(int)> fn,
                           std::function<void(int)> released=nullptr){
            auto *h=new QHBoxLayout();
            auto *l=new QLabel(name); l->setFixedWidth(86); h->addWidget(l);
            auto *s=new QSlider(Qt::Horizontal); s->setRange(0,100); s->setValue(val);
            connect(s,&QSlider::valueChanged,this,fn);
            if(released) connect(s,&QSlider::sliderReleased,this,
                                 [s,released]{ released(s->value()); });
            h->addWidget(s); lay->addLayout(h);
        };
        sliderRow("Volume",currentVolume(),[](int v){
            writeCfg("soundVol",QString::number(v));
            QProcess::execute("wpctl",{"set-volume","@DEFAULT_AUDIO_SINK@",QString::number(v)+"%"}); QProcess::execute("amixer",{"-q","sset","Master",QString::number(v)+"%"});
        });
        sliderRow("Brightness",currentBrightness(),
                  [](int v){ setBrightness(v,false); },
                  [](int v){ setBrightness(v,true); });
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
    // Returns true only if the value was actually written. Direct sysfs
    // write first (udev often allows it), then sudo -n; if both fail and
    // this is the final slider position, offer a terminal password prompt
    // with the value/path passed via the environment, never interpolated.
    static bool setBrightness(int v, bool finalPos){
        static qint64 lastWarn=0;
        QString bd=backlightDir();
        if(bd.isEmpty()){
            if(finalPos) notify("Brightness","No backlight control on this device");
            return false;
        }
        if(!QRegularExpression("^/sys/class/backlight/[A-Za-z0-9_.-]+$").match(bd).hasMatch())
            return false;
        QFile b(bd+"/max_brightness"); if(!b.open(QIODevice::ReadOnly)) return false;
        int mx=QString(b.readAll()).trimmed().toInt();
        if(mx<=0) return false;
        int val=qBound(1, mx*qBound(5,v,100)/100, mx);
        QString path=bd+"/brightness";
        QFile w(path);
        if(w.open(QIODevice::WriteOnly) && w.write(QByteArray::number(val))>0){
            return true;
        }
        int rc=QProcess::execute("sudo", {"-n","sh","-c","printf %s \"$1\" > \"$2\"",
                            "ishu-brightness", QString::number(val), path});
        if(rc==0) return true;
        qint64 now=QDateTime::currentSecsSinceEpoch();
        if(finalPos && now-lastWarn>10){
            lastWarn=now;
            launchTerminalEnv(
              "printf %s \"$ISHU_BRIGHT_VAL\" | sudo tee \"$ISHU_BRIGHT_PATH\" >/dev/null; echo; echo Done. Press Enter.; read",
              {{"ISHU_BRIGHT_VAL",QString::number(val)},{"ISHU_BRIGHT_PATH",path}});
            notify("Brightness","Brightness needs your password in the terminal");
        }
        return false;
    }
private:
    QLabel *appLbl,*clockLbl,*statusLbl;
    QList<QPushButton*> wsBtns;
    QWidget *openPop=nullptr; QString openKind;
};


static QPixmap letterTile(const QString &name, int sz);

// ---------- Start menu (Aero Seven / Eleven) ----------
class StartMenu : public QWidget {
public:
    StartMenu(bool eleven): eleven(eleven){
        setWindowFlags(Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::Tool|Qt::X11BypassWindowManagerHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_DeleteOnClose);
        auto scr=QApplication::primaryScreen()->geometry();
        int W=eleven?640:560, H=eleven?580:600;
        H=qMin(H,scr.height()-taskbarHeightCfg()-24);
        resize(W,H);
        int x=eleven?(scr.width()-W)/2:10;
        move(x,scr.height()-taskbarHeightCfg()-H-10);
        auto *outer=new QVBoxLayout(this); outer->setContentsMargins(0,0,0,0);
        auto *panel=new GlassPanel(); outer->addWidget(panel);
        auto *l=new QVBoxLayout(panel);
        l->setContentsMargins(20,16,20,16); l->setSpacing(10);
        if(eleven) buildEleven(l); else buildSeven(l);
        applyStyle(this);
        show(); raise(); activateWindow();
        animatePop(this,260);
        auto *chk=new QTimer(this);
        connect(chk,&QTimer::timeout,this,[this]{
            if(qEnvironmentVariable("ISHU_DEMO").isEmpty() &&
               QApplication::activeWindow()!=this && !isActiveWindow())
                close();
        });
        chk->start(450);
    }
    void keyPressEvent(QKeyEvent *e) override { if(e->key()==Qt::Key_Escape) close(); }
    QPushButton* appBtn(const App &a, bool grid){
        auto *b=new QPushButton();
        if(grid){
            b->setFixedSize(88,84);
            auto *bl=new QVBoxLayout(b); bl->setContentsMargins(4,8,4,4); bl->setSpacing(4);
            auto *ic=new QLabel(); ic->setPixmap(iconPixmap(a.icon,38));
            ic->setAlignment(Qt::AlignCenter); bl->addWidget(ic);
            auto *n=plainLabel(new QLabel(a.name)); n->setAlignment(Qt::AlignCenter); n->setWordWrap(true);
            n->setStyleSheet("font-size:11px;font-weight:600;background:transparent;");
            bl->addWidget(n);
            b->setStyleSheet("QPushButton{background:transparent;border:none;border-radius:14px;}"
                             "QPushButton:hover{background:rgba(255,255,255,40);}");
        } else {
            b->setFixedHeight(46);
            auto *bl=new QHBoxLayout(b); bl->setContentsMargins(10,4,10,4); bl->setSpacing(12);
            auto *ic=new QLabel(); ic->setPixmap(iconPixmap(a.icon,32)); bl->addWidget(ic);
            auto *n=plainLabel(new QLabel(a.name));
            n->setStyleSheet("font-weight:600;background:transparent;");
            bl->addWidget(n); bl->addStretch();
            b->setStyleSheet("QPushButton{background:transparent;border:none;border-radius:10px;text-align:left;}"
                             "QPushButton:hover{background:rgba(255,255,255,46);}");
        }
        connect(b,&QPushButton::clicked,this,[this,a]{ launchDesktopExec(a.exec,a.terminal); close(); });
        return b;
    }
    void buildSeven(QVBoxLayout *l){
        auto *head=new QHBoxLayout(); head->setSpacing(12);
        QString user=runOut("id",{"-un"},1200).trimmed(); if(user.isEmpty()) user="ishu";
        auto *av=new QLabel(); av->setPixmap(letterTile(user,48)); head->addWidget(av);
        auto *col=new QVBoxLayout(); col->setSpacing(0);
        auto *n=new QLabel(user);
        n->setStyleSheet("font-size:17px;font-weight:800;color:white;background:transparent;");
        auto *s=new QLabel("Ishu OS");
        s->setStyleSheet("color:rgba(255,255,255,200);background:transparent;");
        col->addWidget(n); col->addWidget(s); head->addLayout(col); head->addStretch();
        l->addLayout(head);
        auto *body=new QHBoxLayout(); body->setSpacing(14);
        // left: apps on light glass sheet
        auto *left=new QWidget(); left->setObjectName("card");
        auto *ll=new QVBoxLayout(left); ll->setContentsMargins(8,8,8,8); ll->setSpacing(2);
        listHost=new QWidget(); listLay=new QVBoxLayout(listHost);
        listLay->setContentsMargins(0,0,0,0); listLay->setSpacing(2);
        auto *scroll=new QScrollArea(); scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setWidget(listHost); ll->addWidget(scroll);
        fillSeven("");
        body->addWidget(left,3);
        // right: places + power
        auto *right=new QVBoxLayout(); right->setSpacing(3);
        struct P{QString n; QStringList args;};
        for(auto &it: QList<P>{{"Documents",{"files",homeDir()+"/Documents"}},
                {"Downloads",{"files",homeDir()+"/Downloads"}},
                {"Pictures",{"files",homeDir()+"/Pictures"}},
                {"Music",{"files",homeDir()+"/Music"}},
                {"Ishu Store",{"store"}},{"Ishu Tasks",{"tasks"}},
                {"Ishu Settings",{"settings"}},{"About Ishu OS",{"about"}}}){
            auto *b=new QPushButton(it.n);
            b->setStyleSheet("QPushButton{background:transparent;border:none;border-radius:9px;"
                "padding:8px 12px;text-align:left;color:white;font-weight:600;}"
                "QPushButton:hover{background:rgba(255,255,255,52);}");
            connect(b,&QPushButton::clicked,this,[this,it]{ launchArgs("ishu-shell",it.args); close(); });
            right->addWidget(b);
        }
        right->addStretch();
        body->addLayout(right,2);
        l->addLayout(body,1);
        auto *foot=new QHBoxLayout(); foot->setSpacing(10);
        search=new QLineEdit(); search->setPlaceholderText("Search programs and files");
        connect(search,&QLineEdit::textChanged,this,[this](const QString&q){ fillSeven(q); });
        connect(search,&QLineEdit::returnPressed,this,[this]{ launch("ishu-shell search"); close(); });
        foot->addWidget(search,1);
        auto *power=new QPushButton("⏻  Shut Down"); power->setObjectName("danger");
        connect(power,&QPushButton::clicked,this,[]{ launch("systemctl poweroff"); });
        auto *more=new QPushButton("›"); more->setFixedWidth(36);
        auto *menu=new QMenu(more); applyStyle(menu);
        menu->addAction("Lock",[]{ launch("ishu-shell lock"); });
        menu->addAction("Sleep",[]{ launch("systemctl suspend"); });
        menu->addAction("Restart",[]{ launch("systemctl reboot"); });
        connect(more,&QPushButton::clicked,this,[more,menu]{
            menu->exec(more->mapToGlobal(QPoint(0,-120))); });
        foot->addWidget(power); foot->addWidget(more);
        l->addLayout(foot);
        search->setFocus();
    }
    void fillSeven(const QString &q){
        QLayoutItem *i;
        while((i=listLay->takeAt(0))){ if(i->widget()) i->widget()->deleteLater(); delete i; }
        int shown=0;
        for(auto &a: desktopApps()){
            if(!q.isEmpty() && !a.name.contains(q,Qt::CaseInsensitive)) continue;
            listLay->addWidget(appBtn(a,false));
            if(++shown>=12) break;
        }
        if(shown==0){
            auto *e=new QLabel("No programs found"); e->setObjectName("muted");
            listLay->addWidget(e);
        }
        listLay->addStretch();
    }
    void buildEleven(QVBoxLayout *l){
        search=new QLineEdit(); search->setPlaceholderText("Search for apps, settings and documents");
        search->setStyleSheet("font-size:14px;padding:11px 18px;border-radius:22px;");
        connect(search,&QLineEdit::returnPressed,this,[this]{ launch("ishu-shell search"); close(); });
        l->addWidget(search);
        auto *pin=new QLabel("Pinned");
        pin->setStyleSheet("font-weight:800;font-size:15px;background:transparent;");
        l->addWidget(pin);
        auto *grid=new QGridLayout(); grid->setSpacing(6);
        auto apps=desktopApps();
        int r=0,c=0;
        for(auto &a: apps){
            grid->addWidget(appBtn(a,true),r,c);
            if(++c>=6){ c=0; r++; if(r>=3) break; }
        }
        grid->setColumnStretch(0,1); grid->setColumnStretch(1,1);
        l->addLayout(grid);
        auto *rec=new QLabel("Recommended");
        rec->setStyleSheet("font-weight:800;font-size:15px;background:transparent;");
        l->addWidget(rec);
        auto *rrow=new QHBoxLayout(); rrow->setSpacing(10);
        struct P{QString n; QStringList args; QString icon;};
        for(auto &it: QList<P>{{"Ishu Store",{"store"},"/usr/share/ishu/icons/store.png"},
                {"Ishu Settings",{"settings"},"/usr/share/ishu/icons/settings.png"},
                {"Ishu Tasks",{"tasks"},"/usr/share/ishu/icons/apps.png"},
                {"Documents",{"files",homeDir()+"/Documents"},"/usr/share/ishu/icons/files.png"}}){
            auto *b=new QPushButton(); b->setFixedHeight(58);
            auto *bl=new QHBoxLayout(b); bl->setContentsMargins(12,6,12,6); bl->setSpacing(10);
            auto *ic=new QLabel(); ic->setPixmap(iconPixmap(it.icon,30)); bl->addWidget(ic);
            auto *n=new QLabel(it.n); n->setStyleSheet("font-weight:600;background:transparent;");
            bl->addWidget(n); bl->addStretch();
            connect(b,&QPushButton::clicked,this,[this,it]{ launchArgs("ishu-shell",it.args); close(); });
            rrow->addWidget(b,1);
        }
        l->addLayout(rrow);
        l->addStretch();
        auto *foot=new QHBoxLayout();
        QString user=runOut("id",{"-un"},1200).trimmed(); if(user.isEmpty()) user="ishu";
        auto *av=new QLabel(); av->setPixmap(letterTile(user,36)); foot->addWidget(av);
        auto *n=new QLabel(user); n->setStyleSheet("font-weight:700;background:transparent;");
        foot->addWidget(n); foot->addStretch();
        struct B{QString t,c;};
        for(auto &it: QList<B>{{"☾","systemctl suspend"},{"↻","systemctl reboot"},{"⏻","systemctl poweroff"}}){
            auto *b=new QPushButton(it.t); b->setFixedSize(42,42);
            b->setStyleSheet("border-radius:21px;font-size:17px;");
            connect(b,&QPushButton::clicked,this,[it]{ launch(it.c); });
            foot->addWidget(b);
        }
        l->addLayout(foot);
        search->setFocus();
    }
private:
    bool eleven; QLineEdit *search=nullptr;
    QWidget *listHost=nullptr; QVBoxLayout *listLay=nullptr;
};

// ---------- Taskbar (Aero Seven / Eleven) ----------
class Taskbar : public QWidget {
public:
    Taskbar(){
        eleven=(preset()=="eleven");
        setWindowTitle("Ishu Taskbar");
        setWindowFlags(Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::Tool|Qt::X11BypassWindowManagerHint);
        setAttribute(Qt::WA_TranslucentBackground);
        auto scr=QApplication::primaryScreen()->geometry();
        int h=taskbarHeightCfg();
        int extra=eleven?0:16; // Aero Seven orb overlaps above the bar
        setGeometry(0,scr.height()-h-extra,scr.width(),h+extra); // flush bottom
        homeY=y();
        auto *lay=new QHBoxLayout(this);
        lay->setContentsMargins(eleven?14:8,extra+3,eleven?14:0,3); lay->setSpacing(6);
        if(eleven){
            auto *widgets=new QPushButton(QDate::currentDate().toString("ddd d MMM")+"\nIshu OS");
            widgets->setStyleSheet("background:transparent;border:none;text-align:left;"
                "font-weight:600;padding:2px 10px;border-radius:10px;");
            connect(widgets,&QPushButton::clicked,this,[]{ launch("ishu-shell clock"); });
            lay->addWidget(widgets);
            lay->addStretch();
        }
        // start button
        auto *start=new QPushButton();
        if(eleven){
            start->setFixedSize(46,height()-10);
            start->setIcon(QIcon("/usr/share/ishu/icons/logo.png"));
            start->setIconSize({34,34});
            start->setStyleSheet("QPushButton{background:transparent;border:none;border-radius:10px;}"
                                 "QPushButton:hover{background:rgba(255,255,255,42);}");
        } else {
            start->setFixedSize(54,54);
            start->setIcon(QIcon("/usr/share/ishu/icons/logo.png"));
            start->setIconSize({38,38});
            start->setToolTip("Start");
            start->setStyleSheet(
              "QPushButton{background:qradialgradient(cx:0.35,cy:0.3,radius:0.9,"
              "stop:0 rgba(190,240,255,235),stop:0.55 rgba(70,160,225,225),stop:1 rgba(18,80,150,235));"
              "border:1px solid rgba(255,255,255,190);border-radius:27px;}"
              "QPushButton:hover{background:qradialgradient(cx:0.35,cy:0.3,radius:0.9,"
              "stop:0 rgba(225,250,255,245),stop:0.55 rgba(110,195,245,235),stop:1 rgba(30,105,180,245));}");
        }
        connect(start,&QPushButton::clicked,this,[this]{ toggleStart(); });
        lay->addWidget(start);
        if(eleven){
            auto *sb=new QPushButton("⌕");
            sb->setFixedSize(46,height()-10);
            sb->setStyleSheet("QPushButton{background:transparent;border:none;border-radius:10px;font-size:20px;}"
                              "QPushButton:hover{background:rgba(255,255,255,42);}");
            sb->setToolTip("Search");
            connect(sb,&QPushButton::clicked,this,[]{ launch("ishu-shell search"); });
            lay->addWidget(sb);
        }
        taskHost=new QWidget();
        taskLay=new QHBoxLayout(taskHost);
        taskLay->setContentsMargins(0,0,0,0); taskLay->setSpacing(eleven?4:6);
        lay->addWidget(taskHost);
        if(eleven) lay->addStretch(); else lay->addStretch();
        // tray
        trayLbl=new QLabel(); trayLbl->setStyleSheet("background:transparent;font-weight:600;color:white;");
        lay->addWidget(trayLbl);
        clockBtn=new QPushButton();
        clockBtn->setStyleSheet("QPushButton{background:transparent;border:none;border-radius:10px;"
            "font-weight:600;padding:2px 10px;color:white;}"
            "QPushButton:hover{background:rgba(255,255,255,42);}");
        connect(clockBtn,&QPushButton::clicked,this,[]{ launch("ishu-shell clock"); });
        lay->addWidget(clockBtn);
        if(!eleven){
            auto *showDesk=new QPushButton();
            showDesk->setFixedWidth(14); showDesk->setToolTip("Show desktop");
            showDesk->setStyleSheet("QPushButton{background:rgba(255,255,255,36);border:none;"
                "border-left:1px solid rgba(255,255,255,90);}"
                "QPushButton:hover{background:rgba(255,255,255,90);}");
            connect(showDesk,&QPushButton::clicked,this,[]{
                sendClientMsg(DefaultRootWindow(xDisplay()),"_NET_SHOWING_DESKTOP",1);
            });
            lay->addWidget(showDesk);
        }
        applyStyle(this);
        if(!eleven){ trayLbl->setStyleSheet("background:transparent;font-weight:600;color:white;"); }
        else { trayLbl->setStyleSheet("background:transparent;font-weight:600;"); 
               clockBtn->setStyleSheet("QPushButton{background:transparent;border:none;border-radius:10px;font-weight:600;padding:2px 10px;}QPushButton:hover{background:rgba(255,255,255,42);}"); }
        show(); raise();
        rebuild();
        auto *t=new QTimer(this);
        connect(t,&QTimer::timeout,this,[this]{ tick(); });
        t->start(1000); tick();
        auto *rt=new QTimer(this);
        connect(rt,&QTimer::timeout,this,[this]{ rebuild(); });
        rt->start(2500);
        if(cfgBool("autohide",false))
            QTimer::singleShot(1800,this,[this]{ slideTo(QApplication::primaryScreen()->geometry().height()-6); });
        QString demo=qEnvironmentVariable("ISHU_DEMO");
        if(demo=="start") QTimer::singleShot(700,this,[this]{ toggleStart(); });
    }
    void toggleStart(){
        if(startMenu){ startMenu->close(); startMenu=nullptr; return; }
        startMenu=new StartMenu(eleven);
        connect(startMenu,&QObject::destroyed,this,[this]{ startMenu=nullptr; });
        playSound("pop");
    }
    void slideTo(int ty){
        auto *a=new QPropertyAnimation(this,"geometry",this);
        a->setDuration(animMs(240)); a->setStartValue(geometry());
        a->setEndValue(QRect(x(),ty,width(),height()));
        a->setEasingCurve(springCurve());
        a->start(QAbstractAnimation::DeleteWhenStopped);
    }
    void enterEvent(QEnterEvent*) override { if(y()!=homeY) slideTo(homeY); }
    void leaveEvent(QEvent*) override {
        if(cfgBool("autohide",false))
            QTimer::singleShot(650,this,[this]{
                if(!geometry().contains(QCursor::pos()))
                    slideTo(QApplication::primaryScreen()->geometry().height()-6);
            });
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        double ga=glassAlpha();
        int extra=eleven?0:16;
        QRect bar(0,extra,width(),height()-extra);
        QLinearGradient g(0,extra,0,height());
        if(eleven){
            bool d=darkMode();
            if(d){ g.setColorAt(0,QColor(48,52,68,int(225*ga))); g.setColorAt(1,QColor(34,36,50,int(230*ga))); }
            else { g.setColorAt(0,QColor(250,252,255,int(232*ga))); g.setColorAt(1,QColor(238,243,250,int(236*ga))); }
            p.fillRect(bar,g);
            p.setPen(d?QColor(255,255,255,44):QColor(0,0,0,34));
            p.drawLine(0,extra,width(),extra);
        } else {
            // Aero glass: aqua gradient + strong top gloss band
            g.setColorAt(0,QColor(120,190,235,int(205*ga)));
            g.setColorAt(0.45,QColor(45,105,165,int(200*ga)));
            g.setColorAt(0.52,QColor(22,66,120,int(212*ga)));
            g.setColorAt(1,QColor(10,40,84,int(224*ga)));
            p.fillRect(bar,g);
            QLinearGradient sheen(0,extra,0,extra+bar.height()/2);
            sheen.setColorAt(0,QColor(255,255,255,120));
            sheen.setColorAt(1,QColor(255,255,255,0));
            p.fillRect(QRect(0,extra,width(),bar.height()/2),sheen);
            p.setPen(QColor(255,255,255,170)); p.drawLine(0,extra,width(),extra);
            p.setPen(QColor(0,0,0,90)); p.drawLine(0,height()-1,width(),height()-1);
        }
    }
    void rebuild(){
        // signature to avoid rebuilding (and flicker) when nothing changed
        auto wins=windowList();
        QString sig;
        for(auto &w:wins) sig+=QString::number((qulonglong)w.id)+w.title+(w.minimized?"m":"")+";";
        sig+=QString::number(currentDesktop());
        if(sig==lastSig) return;
        lastSig=sig;
        QLayoutItem *i;
        while((i=taskLay->takeAt(0))){ if(i->widget()) i->widget()->deleteLater(); delete i; }
        auto cmds=runningCmdlines();
        int iconSz=dockIconCfg();
        for(auto &a: pinnedApps()){
            bool run=false;
            for(auto &c:cmds) if(c.contains(a.match)){ run=true; break; }
            auto *b=new QPushButton();
            b->setToolTip(a.name);
            if(eleven){
                b->setFixedSize(48,height()-10);
                b->setIcon(QIcon(iconPixmap(a.icon,iconSz)));
                b->setIconSize({iconSz,iconSz});
                b->setStyleSheet(QString(
                  "QPushButton{background:%1;border:none;border-radius:10px;"
                  "border-bottom:3px solid %2;}"
                  "QPushButton:hover{background:rgba(255,255,255,46);}")
                  .arg(run?"rgba(255,255,255,34)":"transparent",
                       run?accentHex():"transparent"));
            } else {
                b->setFixedSize(52,taskbarHeightCfg()-12);
                b->setIcon(QIcon(iconPixmap(a.icon,iconSz)));
                b->setIconSize({iconSz,iconSz});
                b->setStyleSheet(QString(
                  "QPushButton{background:%1;border:1px solid %2;border-radius:9px;}"
                  "QPushButton:hover{background:rgba(255,255,255,80);}")
                  .arg(run?"rgba(255,255,255,66)":"rgba(255,255,255,18)",
                       run?"rgba(255,255,255,150)":"rgba(255,255,255,44)"));
            }
            connect(b,&QPushButton::clicked,this,[a]{ launchDesktopExec(a.exec,a.terminal); });
            b->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(b,&QWidget::customContextMenuRequested,this,[this,a,run](const QPoint&pos){
                QMenu m; applyStyle(&m);
                QAction *open=m.addAction("Open "+a.name);
                QAction *quit=run?m.addAction("Quit "+a.name):nullptr;
                QAction *sel=m.exec(qobject_cast<QWidget*>(sender())->mapToGlobal(pos));
                if(sel==open) launchDesktopExec(a.exec,a.terminal);
                else if(quit&&sel==quit){ killByMatch(a.match); lastSig=""; rebuild(); }
            });
            taskLay->addWidget(b);
        }
        if(!eleven){
            // running window buttons with labels, like a classic taskbar
            for(auto &w: wins){
                auto *b=new QPushButton(w.title.left(22));
                b->setFixedHeight(taskbarHeightCfg()-12);
                b->setMaximumWidth(190);
                b->setStyleSheet(QString(
                  "QPushButton{background:%1;border:1px solid rgba(255,255,255,120);"
                  "border-radius:9px;color:white;font-weight:600;padding:4px 14px;text-align:left;}"
                  "QPushButton:hover{background:rgba(255,255,255,92);}")
                  .arg(w.minimized?"rgba(255,255,255,26)":"rgba(255,255,255,58)"));
                Window id=w.id;
                connect(b,&QPushButton::clicked,this,[id]{ activateXWindow(id); });
                taskLay->addWidget(b);
            }
        }
    }
    int tickN=0; QString lastClock;
    void tick(){
        raise();
        QString clk=clockText(false)+"\n"+QDate::currentDate().toString("d MMM yyyy");
        if(clk!=lastClock){ lastClock=clk; clockBtn->setText(clk); }
        if(tickN++%20!=0) return;
        QString s;
        if(wifiShow().contains("connected")) s+="Wi-Fi  ";
        if(cfgBool("batteryPct",true)){
            QDir ps("/sys/class/power_supply");
            for(auto &e: ps.entryList(QDir::Dirs|QDir::NoDotAndDotDot)){
                if(!e.startsWith("BAT")) continue;
                QFile f(ps.filePath(e+"/capacity"));
                if(f.open(QIODevice::ReadOnly)){ s+="▰ "+QString(f.readAll()).trimmed()+"%"; break; }
            }
        }
        trayLbl->setText(s);
    }
private:
    bool eleven; int homeY=0; QString lastSig;
    QWidget *taskHost=nullptr; QHBoxLayout *taskLay=nullptr;
    QLabel *trayLbl=nullptr; QPushButton *clockBtn=nullptr;
    StartMenu *startMenu=nullptr;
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
     {"Mesa Vulkan Drivers","Vulkan graphics drivers","mesa-vulkan-drivers","Gaming",false},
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
     {"Wine","Run Windows apps (includes 32-bit support)","wine","Gaming",false},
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
    static QHash<QString,QPixmap> cache; QString key=name+"@"+QString::number(sz);
    auto it=cache.find(key); if(it!=cache.end()) return it.value();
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
    cache.insert(key,pm); return pm;
}

class Store : public QWidget {
public:
    Store(){
        setWindowTitle("Ishu Store"); resize(1020,560);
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
            storeTerminal("update","");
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
        showCat("Discover"); placeWindow(this); show(); animateIn(this,14,220);
        QTimer::singleShot(60,this,[this]{ loadPkgs(); showCat(curCat); });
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
        auto *n=plainLabel(new QLabel(it.name)); n->setStyleSheet("font-weight:700;font-size:15px;background:transparent;");
        l->addWidget(n);
        auto *d=plainLabel(new QLabel(it.desc)); d->setObjectName("muted"); d->setWordWrap(true);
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
        int cols=qMax(1,(width()-270)/244);
        for(auto &it: items){
            grid->addWidget(card(it),r,c);
            if(++c>=cols){ c=0; r++; }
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
        // async: apt-cache/flatpak can take seconds, never freeze the window
        auto *proc=new QProcess(this);
        connect(proc,&QProcess::finished,this,[this,proc,items,q](int,QProcess::ExitStatus) mutable {
            QString out=QString::fromUtf8(proc->readAllStandardOutput());
            finishSearch(items,out,q);
            proc->deleteLater();
        });
        proc->start("apt-cache",{"search","--names-only","--",q});
    }
    void finishSearch(QList<StoreItem> items, const QString &out, const QString &q){
        int shown=0;
        for(auto &line: out.split('\n')){
            if(shown>=15) break;
            auto parts=line.split(" - "); if(parts.size()<2) continue;
            items.append({parts[0],parts.mid(1).join(" - ").left(72),parts[0],"Search",false});
            shown++;
        }
        if(QFile::exists("/usr/bin/flatpak")){
            QString fo=runOut("flatpak",{"search","--columns=name,description,application","--",q},3500);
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
    // One step of a store action: an argv list, never a shell string.
    // optional steps may fail without failing the whole action.
    struct Step { QStringList argv; bool optional; };
    static bool isEssentialPkg(const QString &pkg){
        static const QStringList exact={"systemd","sudo","apt","dpkg","flatpak",
            "libc6","bash","coreutils","util-linux","init","login","passwd"};
        if(exact.contains(pkg)) return true;
        for(auto &pre: {"linux-image","ishu","xserver","mesa","libqt6"})
            if(pkg.startsWith(pre)) return true;
        return false;
    }
    // Admin actions run in a terminal: post-install sudo needs a password
    // and there is no polkit agent in the rootfs for pkexec to prompt with.
    // The script is a compile-time constant; the validated package name,
    // action and username travel via the environment only.
    void storeTerminal(const QString &action, const QString &pkg){
        if(!QStringList({"install","remove","wine","docker",
                         "flatpak-bootstrap","update"}).contains(action)) return;
        if(!pkg.isEmpty() &&
           !QRegularExpression("^[A-Za-z0-9][A-Za-z0-9._+-]*$").match(pkg).hasMatch()){
            notify("Ishu Store","That package name looks wrong, so nothing was run.");
            return;
        }
        QString user=runOut("id",{"-un"},1200).trimmed();
        if(!QRegularExpression("^[a-z_][a-z0-9_-]*$").match(user).hasMatch())
            user="ishu";
        launchTerminalEnv(
          "case \"$ISHU_ACTION\" in "
          "install) sudo apt-get update && sudo apt-get install -y -- \"$ISHU_PKG\";; "
          "remove) sudo apt-get remove -y -- \"$ISHU_PKG\";; "
          "wine) sudo dpkg --add-architecture i386 && sudo apt-get update && "
          "sudo apt-get install -y --install-recommends wine wine32;; "
          "docker) sudo apt-get update && sudo apt-get install -y -- docker.io && "
          "sudo usermod -aG docker \"$ISHU_USER\" && "
          "echo 'Added to the docker group. Log out and back in for it to apply.';; "
          "flatpak-bootstrap) sudo apt-get update && sudo apt-get install -y -- flatpak && "
          "flatpak remote-add --user --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo && "
          "flatpak install -y --user flathub \"$ISHU_PKG\";; "
          "update) sudo apt-get update && sudo apt-get upgrade -y; "
          "command -v flatpak >/dev/null && flatpak update -y --user;; "
          "*) echo 'Unknown action';; esac; "
          "echo; echo Done. Press Enter.; read",
          {{"ISHU_ACTION",action},{"ISHU_PKG",pkg},{"ISHU_USER",user}});
        notify("Ishu Store","Enter your password in the terminal to continue");
    }
    void storeAction(const StoreItem &it, bool install){
        // Package names come from the catalog or from apt/flatpak search
        // output: validate strictly and pass as a single argument / env.
        bool valid = it.flatpak
            ? QRegularExpression("^[A-Za-z0-9][A-Za-z0-9._-]*$").match(it.pkg).hasMatch()
            : QRegularExpression("^[a-z0-9][a-z0-9.+-]*$").match(it.pkg).hasMatch();
        if(!valid){ notify("Ishu Store","That package name looks wrong, so nothing was run."); return; }
        if(!install){
            if(!it.flatpak && isEssentialPkg(it.pkg)){
                warnPlain(this,"Ishu Store",
                    it.name+" is part of the system and cannot be removed here.");
                return;
            }
            if(!confirmPlain(this,"Remove "+it.name,
                    "Remove "+it.name+" ("+it.pkg+") from this device?"))
                return;
        }
        if(it.flatpak && install && !QFile::exists("/usr/bin/flatpak")){
            storeTerminal("flatpak-bootstrap", it.pkg); return;
        }
        if(it.flatpak){
            // --user Flatpak needs no admin password: GUI progress is fine.
            QList<Step> steps;
            if(install){
                steps.append({{"flatpak","remote-add","--user","--if-not-exists","flathub",
                               "https://flathub.org/repo/flathub.flatpakrepo"},false});
                steps.append({{"flatpak","install","-y","--user","flathub",it.pkg},false});
            } else {
                steps.append({{"flatpak","uninstall","-y","--user",it.pkg},false});
            }
            runAction((install?"Installing ":"Removing ")+it.name, steps);
            return;
        }
        // apt path: terminal route so sudo can ask for a password.
        if(install && it.pkg=="wine") storeTerminal("wine", it.pkg);
        else if(install && it.pkg=="docker.io") storeTerminal("docker", it.pkg);
        else storeTerminal(install?"install":"remove", it.pkg);
    }
    // progress sheet with live log — no silent failures
    void runAction(const QString &title, const QList<Step> &steps){
        auto *sheet=new QWidget(this);
        sheet->setGeometry(rect());
        sheet->setAttribute(Qt::WA_TranslucentBackground);
        auto *lay=new QVBoxLayout(sheet); lay->setAlignment(Qt::AlignCenter);
        auto *panel=new GlassPanel(); panel->setFixedSize(560,420);
        auto *pl=new QVBoxLayout(panel); pl->setContentsMargins(24,20,24,20); pl->setSpacing(10);
        auto *t=new QLabel(title); t->setObjectName("title"); pl->addWidget(t);
        auto *bar=new QSlider(Qt::Horizontal); bar->setRange(0,100); bar->setEnabled(false);
        pl->addWidget(bar);
        auto *log=new QTextEdit(); log->setReadOnly(true); log->setAcceptRichText(false); log->setAcceptRichText(false);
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
            appendPlain(log, QString::fromUtf8(proc->readAllStandardOutput()).trimmed());
        });
        auto cancelled=QSharedPointer<bool>::create(false);
        connect(cancel,&QPushButton::clicked,sheet,[proc,cancelled]{
            *cancelled=true;
            // Steps run under setsid, so the child pid is its process
            // group id: kill the whole group, not just the wrapper, or
            // flatpak/apt children keep running after Cancel.
            qint64 pid=proc->processId();
            if(pid>1){
                kill(-(pid_t)pid, SIGTERM);
                QTimer::singleShot(1500,proc,[proc,pid]{
                    if(proc->state()!=QProcess::NotRunning){
                        kill(-(pid_t)pid, SIGKILL);
                        proc->kill();
                    }
                });
            } else proc->kill();
        });
        connect(done,&QPushButton::clicked,sheet,[this,sheet]{ sheet->deleteLater(); loadPkgs(true); showCat(curCat); });
        // Run steps one argv at a time; stop at the first required failure.
        auto state=QSharedPointer<int>::create(0);       // next step index
        auto failCode=QSharedPointer<int>::create(0);    // first required failure
        auto advance=QSharedPointer<std::function<void(int)>>::create();
        *advance=[this,proc,steps,state,failCode,cancelled,pulse,bar,done,cancel,log,title](int code){
            if(code!=0 && *state>0 && !steps[*state-1].optional && *failCode==0)
                *failCode=code;
            bool stop = *cancelled || *failCode!=0 || *state>=steps.size();
            if(!stop){
                const Step &st=steps[*state]; (*state)++;
                appendPlain(log, "$ "+st.argv.join(' '));
                // setsid wrapper: new session/process group for Cancel.
                proc->start("setsid", st.argv);
                return;
            }
            pulse->stop(); bar->setValue(100);
            bool ok=(*failCode==0 && !*cancelled);
            appendPlain(log, *cancelled? "\nCancelled."
                : ok? "\nFinished successfully."
                : "\nSomething went wrong (code "+QString::number(*failCode)+"). Check the messages above and your connection.");
            done->setEnabled(true); cancel->setEnabled(false);
            notify("Ishu Store", ok? title+" — done" : title+" — failed");
            playSound(ok?"pop":"error");
        };
        connect(proc,&QProcess::finished,sheet,
            [advance](int code,QProcess::ExitStatus){ (*advance)(code); });
        connect(proc,&QProcess::errorOccurred,sheet,
            [advance](QProcess::ProcessError e){
                if(e==QProcess::FailedToStart) (*advance)(127);
            });
        (*advance)(0);
    }
private:
    QLabel *heading,*sub; QWidget *gridHost; QGridLayout *grid;
    QLineEdit *search; QList<QPushButton*> catBtns; QString curCat="Discover";
};

// ---------- Settings / About ----------
class Settings : public QWidget {
public:
    Settings(bool about=false, const QString &startPage=""){
        setWindowTitle("Ishu Settings"); resize(880,560);
        setAttribute(Qt::WA_TranslucentBackground);
        auto *lay=new QHBoxLayout(this); lay->setContentsMargins(0,0,0,0); lay->setSpacing(0);
        auto *side=new QWidget(); side->setFixedWidth(216);
        auto *sl=new QVBoxLayout(side); sl->setContentsMargins(16,20,16,16); sl->setSpacing(4);
        auto *t=new QLabel("Ishu Settings"); t->setObjectName("title"); sl->addWidget(t);
        sl->addSpacing(10);
        pages=new QStackedWidget();
        QStringList names={"Appearance","Customize","Network","Sound","Display","Power","Users","Shortcuts","About"};
        for(int i=0;i<names.size();i++){
            auto *b=new QPushButton(names[i]); b->setObjectName("side");
            connect(b,&QPushButton::clicked,this,[this,i,b]{ select(i,b); });
            sideBtns.append(b); sl->addWidget(b);
        }
        sl->addStretch();
        // lazy pages: building all upfront blocked opening (network/about probes)
        builders={ [this]{ return appearancePage(); }, [this]{ return customizePage(); },
          [this]{ return networkPage(); }, [this]{ return soundPage(); },
          [this]{ return displayPage(); }, [this]{ return powerPage(); },
          [this]{ return usersPage(); }, [this]{ return shortcutsPage(); },
          [this]{ return aboutPage(); } };
        for(int i=0;i<names.size();i++) pages->addWidget(new QWidget());
        built.fill(false,names.size());
        lay->addWidget(side); lay->addWidget(pages);
        applyStyle(this);
        int start=about?8:(startPage=="customize"?1:0);
        select(start, sideBtns[start]);
        placeWindow(this); show(); animateIn(this,14,220);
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
        if(i<built.size() && !built[i]){
            built[i]=true;
            QWidget *w=builders[i]();
            QWidget *old=pages->widget(i);
            pages->removeWidget(old); old->deleteLater();
            pages->insertWidget(i,w);
            applyStyle(this);
        }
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
            b->setStyleSheet(s?"background:"+accentHex()+";color:white;border:none;border-radius:12px;padding:8px 16px;font-weight:600;"
                              :"background:rgba(128,128,140,60);border:none;border-radius:12px;padding:8px 16px;");
        };
        paint(on);
        connect(b,&QPushButton::toggled,b,[paint,fn](bool s){ paint(s); fn(s); });
        return b;
    }
    // Like switchBtn, but fn returns the state that is actually in effect
    // after trying; the switch snaps back if the change did not happen.
    QPushButton* switchBtnChecked(const QString &label, bool on, bool enabled,
                                  std::function<bool(bool)> fn){
        auto *b=new QPushButton(); b->setCheckable(true); b->setChecked(on);
        b->setEnabled(enabled);
        auto paint=[b,label](bool s){
            b->setText(label+"   "+(s?"On":"Off"));
            b->setStyleSheet(s?"background:"+accentHex()+";color:white;border:none;border-radius:12px;padding:8px 16px;font-weight:600;"
                              :"background:rgba(128,128,140,60);border:none;border-radius:12px;padding:8px 16px;");
        };
        paint(on);
        connect(b,&QPushButton::toggled,b,[b,paint,fn](bool s){
            bool actual=fn(s);
            if(actual!=s){ b->blockSignals(true); b->setChecked(actual); b->blockSignals(false); }
            paint(actual);
        });
        return b;
    }
    QWidget* appearancePage(){
        auto *w=page("Appearance"); auto *l=(QVBoxLayout*)w->layout();
        auto *row=new QHBoxLayout(); row->setSpacing(12);
        for(bool dark: {false,true}){
            auto *card=new QPushButton(dark?"Dark":"Light");
            card->setFixedSize(190,104);
            QString wp=dark?"/usr/share/ishu/wallpaper-dark.png":"/usr/share/ishu/wallpaper-light.png";
            card->setIcon(QIcon(wp)); card->setIconSize({96,58});
            card->setStyleSheet(QString("border-radius:16px;font-weight:700;padding:8px;"
                "background:%1;color:%2;border:2px solid %3;")
                .arg(dark?"rgba(30,30,44,220)":"rgba(245,246,250,230)",
                     dark?"white":"#1c1c22",
                     darkMode()==dark?accentHex():"transparent"));
            connect(card,&QPushButton::clicked,this,[dark]{ setDark(dark); notify("Appearance",dark?"Dark mode on":"Light mode on"); });
            row->addWidget(card);
        }
        row->addStretch(); l->addLayout(row);
        l->addWidget(new QLabel("Wallpaper"));
        auto *wrow=new QGridLayout(); wrow->setSpacing(10); int wcol=0,wrowI=0;
        struct WP{QString n,p;};
        for(auto &wp: QList<WP>{{"Ishu",""},{"Aurora","/usr/share/ishu/wallpaper-aurora.png"},
                                {"Sunset","/usr/share/ishu/wallpaper-sunset.png"},
                                {"Light","/usr/share/ishu/wallpaper-light.png"},
                                {"Ocean","/usr/share/ishu/wallpaper-ocean.png"},
                                {"Ember","/usr/share/ishu/wallpaper-ember.png"},
                                {"Dark","/usr/share/ishu/wallpaper-dark.png"},
                                {"Frutiger","/usr/share/ishu/wallpaper-frutiger.png"},
                                {"Aero","/usr/share/ishu/wallpaper-seven.png"},
                                {"Bloom","/usr/share/ishu/wallpaper-eleven.png"}}){
            auto *b=new QPushButton(wp.n); b->setFixedSize(118,84); b->setToolTip(wp.n+" wallpaper");
            QString img=wp.p.isEmpty()?wallpaperPath():wp.p;
            b->setIcon(QIcon(img)); b->setIconSize({42,28});
            connect(b,&QPushButton::clicked,this,[wp]{
                writeCfg("wallpaper",wp.p); reloadShell();
                notify("Wallpaper",wp.n+" wallpaper applied");
            });
            wrow->addWidget(b,wrowI,wcol); if(++wcol>=4){ wcol=0; wrowI++; }
        }
        l->addLayout(wrow);
        auto *customWp=new QPushButton("Use My Own Picture…");
        connect(customWp,&QPushButton::clicked,this,[this]{
            QString path=QFileDialog::getOpenFileName(this,"Choose Wallpaper",
                homeDir()+"/Pictures","Images (*.png *.jpg *.jpeg *.webp *.bmp)");
            if(path.isEmpty()) return;
            writeCfg("wallpaper",path); reloadShell();
            notify("Wallpaper","Your picture is now the wallpaper");
        });
        l->addWidget(customWp);
        l->addWidget(new QLabel("Accent Colour"));
        auto *arow=new QHBoxLayout(); arow->setSpacing(10);
        for(auto &ac: QList<QPair<QString,QString>>{{"Blue","blue"},{"Purple","purple"},
                {"Pink","pink"},{"Orange","orange"},{"Green","green"},{"Teal","teal"}}){
            auto *b=new QPushButton(ac.first); b->setFixedSize(84,38);
            QString hex=ac.second=="purple"?"#bf5af2":ac.second=="pink"?"#ff375f":
                ac.second=="orange"?"#ff9f0a":ac.second=="green"?"#30d158":
                ac.second=="teal"?"#5ac8fa":"#0a84ff";
            b->setStyleSheet("background:"+hex+";color:white;border-radius:12px;font-weight:700;border:"+
                QString(readCfg("accent","blue")==ac.second?"3px solid white":"none")+";");
            connect(b,&QPushButton::clicked,this,[ac]{ writeCfg("accent",ac.second); reloadShell();
                notify("Appearance",ac.first+" accent on"); });
            arow->addWidget(b);
        }
        arow->addStretch(); l->addLayout(arow);
        auto *trow=new QHBoxLayout(); trow->setSpacing(10);
        trow->addWidget(switchBtn("Animations",animOn(),[](bool on){ writeCfg("animations",on?"on":"off"); }));
        trow->addWidget(switchBtn("Glass Effects",effectsOn(),[](bool on){
            writeCfg("effects",on?"on":"off");
            if(on) restartPicomNow(); else stopPicom();
        }));
        trow->addWidget(switchBtn("Sounds",readCfg("sounds","on")=="on",
            [](bool on){ writeCfg("sounds",on?"on":"off"); }));
        trow->addStretch(); l->addLayout(trow);
        auto *note=new QLabel("Liquid glass stays on by default on every machine. Turn Glass Effects off here only if it feels laggy. More styles and fine tuning live in Customize.");
        note->setObjectName("muted"); note->setWordWrap(true); l->addWidget(note);
        auto *custBtn=new QPushButton("Open Customize");
        custBtn->setObjectName("primary");
        connect(custBtn,&QPushButton::clicked,this,[this]{ select(1,sideBtns[1]); });
        l->addWidget(custBtn);
        l->addStretch(); return scrollWrap(w);
    }
    // ---------- Customize (extreme personalization) ----------
    QTimer *applyTimer=nullptr; bool applyPicom=false;
    void scheduleApply(bool picom=false){
        applyPicom=applyPicom||picom;
        if(!applyTimer){
            applyTimer=new QTimer(this); applyTimer->setSingleShot(true);
            connect(applyTimer,&QTimer::timeout,this,[this]{
                applyCustomize(applyPicom); applyPicom=false;
            });
        }
        applyTimer->start(420);
    }
    QWidget* scrollWrap(QWidget *inner){
        auto *sc=new QScrollArea(); sc->setWidgetResizable(true);
        sc->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        sc->setWidget(inner); return sc;
    }
    void reopenCustomize(){
        QTimer::singleShot(650,this,[]{ launchArgs("ishu-shell", {"settings","customize"}); });
        QTimer::singleShot(700,this,[this]{ close(); });
    }
    QWidget* customizePage(){
        auto *w=page("Customize"); w->setMaximumWidth(636);
        auto *l=(QVBoxLayout*)w->layout();
        auto *hint=new QLabel("Pick a style, then tune every detail. Changes apply live and stay after restart.");
        hint->setObjectName("muted"); hint->setWordWrap(true); l->addWidget(hint);
        // preset cards
        struct Pre{QString id,name,desc,css;};
        QList<Pre> pres={
          {"ishu","Ishu","Top bar and floating dock.",
           "background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #2b3a8f,stop:1 #7a2ea0);color:white;"},
          {"frutiger","Frutiger Aero","Glossy aqua glass and bubbles.",
           "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #d8fbff,stop:0.55 #7fd8f2,stop:1 #35a8dd);color:#043048;"},
          {"seven","Aero Seven","Classic glass taskbar and orb.",
           "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #6db9e8,stop:0.5 #1d5f9e,stop:1 #0a2c54);color:white;"},
          {"eleven","Eleven","Centered taskbar, soft and modern.",
           "background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #274b8f,stop:1 #101c3d);color:white;"},
        };
        auto *grid=new QGridLayout(); grid->setSpacing(12);
        int idx=0;
        for(auto &pr: pres){
            auto *card=new QPushButton(pr.name+"\n"+pr.desc);
            card->setFixedHeight(96);
            card->setMinimumWidth(0);
            card->setMaximumWidth(292);
            card->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
            bool sel=preset()==pr.id;
            card->setStyleSheet(QString("QPushButton{%1border:%2;border-radius:18px;"
                "font-weight:800;font-size:15px;padding:12px;text-align:left;}"
                "QPushButton:hover{border:3px solid %3;}")
                .arg(pr.css, sel?"3px solid "+accentHex():"1px solid rgba(255,255,255,70)",
                     accentHex()));
            connect(card,&QPushButton::clicked,this,[this,pr]{
                applyPreset(pr.id);
                notify("Customize",pr.name+" style applied");
                reopenCustomize();
            });
            grid->addWidget(card,idx/2,idx%2); idx++;
        }
        l->addLayout(grid);
        auto section=[&](const QString &t){
            auto *lb=new QLabel(t);
            lb->setStyleSheet("font-size:16px;font-weight:800;background:transparent;margin-top:8px;");
            l->addWidget(lb);
        };
        auto slider=[&](const QString &label,const QString &key,int mn,int mx,int def,
                        const QString &unit,bool picom=false){
            auto *row=new QHBoxLayout(); row->setSpacing(12);
            auto *lb=new QLabel(label); lb->setFixedWidth(168); row->addWidget(lb);
            auto *s=new QSlider(Qt::Horizontal); s->setRange(mn,mx);
            s->setMinimumWidth(110);
            s->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
            s->setValue(cfgInt(key,def));
            auto *val=new QLabel(QString::number(s->value())+unit);
            val->setFixedWidth(54); val->setObjectName("muted");
            connect(s,&QSlider::valueChanged,this,[this,key,val,unit,picom](int v){
                writeCfg(key,QString::number(v));
                val->setText(QString::number(v)+unit);
                scheduleApply(picom);
            });
            if(key=="soundVol")
                connect(s,&QSlider::sliderReleased,this,[s]{
                    applySoundVolume(s->value());
                    playSound("pop");
                });
            row->addWidget(s,1); row->addWidget(val);
            l->addLayout(row);
        };
        auto toggle=[&](const QString &label,const QString &key,bool def){
            auto *row=new QHBoxLayout();
            row->addWidget(switchBtn(label,cfgBool(key,def),
                [this,key](bool on){
                    writeCfg(key,on?"on":"off");
                    // Glass toggle must actually start/stop the compositor
                    // now, not just write a config value for later.
                    if(key=="effects"){ if(on) restartPicomNow(); else stopPicom(); }
                    scheduleApply();
                }));
            row->addStretch(); l->addLayout(row);
        };
        section("Bar and Dock");
        slider("Bar / taskbar height","barHeight",30,68,preset()=="eleven"?54:preset()=="seven"?46:36," px");
        slider("Dock / taskbar icon size","dockIcon",32,72,48," px");
        slider("Dock magnification","dockMag",0,90,55," %");
        toggle("Auto-hide dock / taskbar","autohide",false);
        section("Glass and Shape");
        slider("Transparency","transparency",0,80,30," %");
        slider("Blur amount","blurAmt",0,6,3,"",true);
        slider("Corner radius","cornerRadius",0,32,18," px",true);
        section("Motion");
        slider("Animation speed","animSpeed",40,220,100," %");
        slider("Jiggle / spring","jiggle",0,100,55," %");
        toggle("Animations","animations",true);
        toggle("Glass effects","effects",true);
        section("Text and Clock");
        slider("Font size","fontSize",11,18,13," px");
        toggle("24-hour clock","clock24",true);
        toggle("Show seconds","clockSec",false);
        toggle("Battery percentage","batteryPct",true);
        section("Desktop");
        slider("Workspaces","workspaces",1,8,4,"");
        toggle("Hot corners","hotCorners",true);
        auto *wbRow=new QHBoxLayout(); wbRow->setSpacing(10);
        wbRow->addWidget(new QLabel("Window buttons"));
        for(auto &wb: QList<QPair<QString,QString>>{{"Left","left"},{"Right","right"}}){
            auto *b=new QPushButton(wb.first);
            if(readCfg("winButtons","left")==wb.second) b->setObjectName("primary");
            connect(b,&QPushButton::clicked,this,[this,wb]{
                writeCfg("winButtons",wb.second); scheduleApply();
                notify("Customize","Window buttons on the "+wb.first.toLower());
            });
            wbRow->addWidget(b);
        }
        wbRow->addStretch(); l->addLayout(wbRow);
        section("Sound");
        toggle("Sound effects","sounds",true);
        slider("Sound volume","soundVol",0,100,80," %");
        section("Theme File");
        auto *frow=new QHBoxLayout(); frow->setSpacing(10);
        auto *exp=new QPushButton("Export Theme");
        connect(exp,&QPushButton::clicked,this,[this]{ exportTheme(); });
        auto *imp=new QPushButton("Import Theme");
        connect(imp,&QPushButton::clicked,this,[this]{ importTheme(); });
        auto *reset=new QPushButton("Reset to Default");
        reset->setObjectName("danger");
        connect(reset,&QPushButton::clicked,this,[this]{
            applyPreset("ishu");
            notify("Customize","Back to the original Ishu style");
            reopenCustomize();
        });
        frow->addWidget(exp); frow->addWidget(imp); frow->addWidget(reset);
        frow->addStretch(); l->addLayout(frow);
        l->addStretch();
        return scrollWrap(w);
    }
    static QStringList themeKeys(){
        return {"preset","theme","accent","wallpaper","barHeight","dockIcon","dockMag",
          "autohide","transparency","blurAmt","cornerRadius","animSpeed","jiggle",
          "animations","effects","fontSize","clock24","clockSec","batteryPct",
          "workspaces","hotCorners","winButtons","sounds","soundVol"};
    }
    void exportTheme(){
        QString path=homeDir()+"/Documents/Ishu-Theme.txt";
        QFile f(path);
        if(f.open(QIODevice::WriteOnly)){
            QTextStream ts(&f);
            ts<<"# Ishu OS theme\n";
            for(auto &k: themeKeys()) ts<<k<<"="<<readCfg(k,"")<<"\n";
            notify("Customize","Theme exported to Documents/Ishu-Theme.txt");
        }
    }
    void importTheme(){
        QString path=QFileDialog::getOpenFileName(this,"Import Ishu Theme",
            homeDir()+"/Documents","Ishu Theme (*.txt);;All Files (*)");
        if(path.isEmpty()) return;
        QFile f(path); if(!f.open(QIODevice::ReadOnly)) return;
        for(auto &line: QString::fromUtf8(f.readAll()).split('\n')){
            int eq=line.indexOf('='); if(eq<1) continue;
            QString k=line.left(eq).trimmed(), v=line.mid(eq+1).trimmed();
            if(themeKeys().contains(k) && !v.isEmpty()) writeCfg(k,v);
        }
        applyCustomize(true);
        notify("Customize","Theme imported");
        reopenCustomize();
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
            if(ssid.isEmpty() || ssid=="No wireless networks found") return;
            // SSID is attacker-controlled (any nearby AP): pass it through
            // the environment only, never inside a shell string.
            launchTerminal("iwctl station wlan0 connect \"$ISHU_SSID\"; echo; echo Done. Press Enter.; read",
                           "ISHU_SSID", ssid);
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
            writeCfg("soundVol",QString::number(v));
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
        connect(bri,&QSlider::valueChanged,this,[](int v){ Bar::setBrightness(v,false); });
        connect(bri,&QSlider::sliderReleased,this,[bri]{ Bar::setBrightness(bri->value(),true); });
        l->addWidget(bri);
        l->addWidget(new QLabel("Display Scaling (for sharp high-resolution screens)"));
        auto *srow=new QHBoxLayout(); srow->setSpacing(8);
        for(auto &sc: QList<QPair<QString,QString>>{{"100%","1"},{"125%","1.25"},{"150%","1.5"},{"200%","2"}}){
            auto *b=new QPushButton(sc.first);
            connect(b,&QPushButton::clicked,this,[sc]{
                if(applyDisplayScale(sc.second)){
                    writeCfg("scale",sc.second);  // re-applied at session start
                    notify("Display","Scaling set to "+sc.first);
                } else {
                    notify("Display","Display scaling could not be applied on this screen");
                }
            });
            srow->addWidget(b);
        }
        srow->addStretch(); l->addLayout(srow);
        l->addWidget(new QLabel("Touchpad"));
        auto *trow2=new QHBoxLayout(); trow2->setSpacing(8);
        auto touchToggle=[this](const QString &label,const QString &key,bool def,
                                const QString &prop){
            return switchBtnChecked(label,cfgBool(key,def),true,
                [key,prop](bool on)->bool{
                    writeCfg(key,on?"on":"off");  // persisted, restored at login
                    if(!xinputAvailable()){
                        notify("Touchpad","Saved, but xinput is not installed so this cannot be applied yet");
                        return on;  // shows the saved choice, not a fake applied state
                    }
                    if(!applyXinputProp(prop,on))
                        notify("Touchpad","No touchpad accepted that setting");
                    return on;
                });
        };
        trow2->addWidget(touchToggle("Tap to Click","tap",true,
                                     "libinput Tapping Enabled"));
        trow2->addWidget(touchToggle("Natural Scroll","natscroll",false,
                                     "libinput Natural Scrolling Enabled"));
        trow2->addStretch(); l->addLayout(trow2);
        if(!xinputAvailable()){
            auto *tnote=new QLabel("Touchpad options are saved for when xinput is installed; they do not apply yet.");
            tnote->setObjectName("muted"); tnote->setWordWrap(true); l->addWidget(tnote);
        }
        l->addWidget(new QLabel("Keyboard Layout"));
        auto *krow=new QHBoxLayout(); krow->setSpacing(8);
        for(auto &kb: QList<QPair<QString,QString>>{{"English","us"},{"Urdu","pk"},{"Arabic","ara"},{"Hindi","in"}}){
            auto *b=new QPushButton(kb.first);
            connect(b,&QPushButton::clicked,this,[kb]{
                if(!QStringList({"us","pk","ara","in"}).contains(kb.second)) return;
                writeCfg("keyboard",kb.second);
                launchArgs("setxkbmap", {kb.second});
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
        {
            FirewallState fw=firewallState();
            prow->addWidget(switchBtnChecked(
                fw.available? "Firewall" : "Firewall (not installed)",
                fw.enabled, fw.available, [](bool on)->bool{
                    QStringList args=on? QStringList{"-n","ufw","--force","enable"}
                                       : QStringList{"-n","ufw","disable"};
                    int rc=QProcess::execute("sudo", args);
                    FirewallState now=firewallState();
                    if(rc==0 && now.enabled==on){
                        writeCfg("firewall",on?"on":"off");
                        notify("Firewall",on?"Firewall on":"Firewall off");
                        return on;
                    }
                    // Needs an admin password: open a terminal for it and
                    // leave the switch showing the real current state.
                    launchTerminal(on? "sudo ufw --force enable; echo; echo Done. Press Enter.; read"
                                     : "sudo ufw disable; echo; echo Done. Press Enter.; read");
                    notify("Firewall","Enter your password in the terminal, then reopen Settings to see the result");
                    return now.enabled;
                }));
        }
        {
            bool auOn=runOut("systemctl",{"is-enabled","ishu-autoupdate.timer"},1500).trimmed()=="enabled";
            prow->addWidget(switchBtnChecked("Automatic Updates",auOn,true,[](bool on)->bool{
                int rc=QProcess::execute("sudo",
                    {"-n","systemctl",on?"enable":"disable","--now","ishu-autoupdate.timer"});
                bool now=runOut("systemctl",{"is-enabled","ishu-autoupdate.timer"},1500).trimmed()=="enabled";
                if(rc==0 && now==on){ writeCfg("autoupdate",on?"on":"off"); return on; }
                launchTerminal(on? "sudo systemctl enable --now ishu-autoupdate.timer; echo; echo Done. Press Enter.; read"
                                 : "sudo systemctl disable --now ishu-autoupdate.timer; echo; echo Done. Press Enter.; read");
                notify("Automatic Updates","Enter your password in the terminal, then reopen Settings to see the result");
                return now;
            }));
        }
        prow->addStretch(); l->addLayout(prow);
        auto *brow=new QHBoxLayout(); brow->setSpacing(8);
        auto *snap=new QPushButton("Back Up My Files");
        connect(snap,&QPushButton::clicked,this,[]{
            launchTerminal("ishu-backup; echo; echo Done. Press Enter.; read");
        });
        auto *trim=new QPushButton("Optimise SSD");
        connect(trim,&QPushButton::clicked,this,[]{
            auto *proc=new QProcess(QCoreApplication::instance());
            connect(proc,&QProcess::finished,proc,[proc](int code,QProcess::ExitStatus){
                if(code==0){
                    notify("Power","SSD optimised");
                } else {
                    launchTerminal("sudo fstrim -av; echo; echo Done. Press Enter.; read");
                    notify("Power","SSD trim needs your password in the terminal");
                }
                proc->deleteLater();
            });
            proc->start("sudo", {"-n","fstrim","-av"});
        });
        brow->addWidget(snap); brow->addWidget(trim); brow->addStretch(); l->addLayout(brow);
        bool hasTlp=QFile::exists("/usr/sbin/tlp") || QFile::exists("/usr/bin/tlp");
        auto *pnote=new QLabel(hasTlp
            ? "Battery saver and thermal care run quietly in the background. VPN: put a WireGuard or OpenVPN config in ~/VPN and connect from Terminal with ishu-vpn."
            : "No battery saver service is installed. VPN: put a WireGuard or OpenVPN config in ~/VPN and connect from Terminal with ishu-vpn.");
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
        auto *n=plainLabel(new QLabel(user)); n->setStyleSheet("font-weight:700;font-size:16px;background:transparent;");
        QStringList groups=runOut("id",{"-nG"},1500).simplified().split(' ');
        bool admin=groups.contains("sudo")||groups.contains("wheel")||groups.contains("admin");
        auto *r=new QLabel(admin?"Administrator":"Standard"); r->setObjectName("muted");
        col->addWidget(n); col->addWidget(r); cl->addLayout(col); cl->addStretch();
        l->addWidget(card);
        auto *pw=new QPushButton("Change Password");
        connect(pw,&QPushButton::clicked,this,[]{
            launchTerminal("passwd; echo; echo Done. Press Enter.; read");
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
            {"Alt + F4","Close window"},{"Ctrl + Super + Arrows","Snap to quarter"},
            {"Super + Shift + ← / →","Move window to desktop"}}){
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
        add("OS","Ishu OS 1.3"); add("Kernel","Linux "+runOut("uname",{"-r"},1500).trimmed());
        add("Desktop","Ishu Desktop"); add("Store","Ishu Store");
        add("Memory",mem);
        if(!cpu.isEmpty()) add("Processor",cpu);
        add("Device",runOut("hostname",{},1500).trimmed());
        { QString gpu;
          for(auto &line: runOut("lspci",{},2500).split('\n')){
              QString low=line.toLower();
              if(low.contains("vga")||low.contains("3d")||low.contains("display")){
                  int c1=line.indexOf(':'), c2=c1<0?-1:line.indexOf(':',c1+1);
                  gpu=(c2>=0? line.mid(c2+1) : line).trimmed(); break;
              }
          }
          if(!gpu.isEmpty()) add("Graphics",gpu);
          bool vk=false;
          bool loader=QFile::exists("/usr/lib/x86_64-linux-gnu/libvulkan.so.1") ||
                      QFile::exists("/usr/lib/libvulkan.so.1") ||
                      QFile::exists("/usr/lib64/libvulkan.so.1");
          if(loader){
              QDir icd("/usr/share/vulkan/icd.d");
              for(auto &fn: icd.entryList({"*.json"},QDir::Files)){
                  QFile jf(icd.filePath(fn));
                  if(!jf.open(QIODevice::ReadOnly)) continue;
                  auto m=QRegularExpression("\"library_path\"\\s*:\\s*\"([^\"]+)\"")
                             .match(QString::fromUtf8(jf.readAll()));
                  if(!m.hasMatch()) continue;
                  QString lib=m.captured(1);
                  if(QFile::exists(lib) ||
                     QFile::exists("/usr/lib/x86_64-linux-gnu/"+QFileInfo(lib).fileName())){
                      vk=true; break;
                  }
              }
          }
          add("Vulkan", vk?"Ready":"Not available");
          bool va=runOut("vainfo",{},1500).contains("VAProfile");
          add("Video Decode", va?"Hardware (VA-API)":"Software"); }
        l->addWidget(card);
        auto *upd=new QPushButton("Check for Updates"); upd->setObjectName("primary");
        connect(upd,&QPushButton::clicked,this,[]{
            launchTerminal("sudo apt-get update && sudo apt-get upgrade -y; echo; echo Ishu OS is up to date. Press Enter.; read");
        });
        l->addWidget(upd);
        l->addStretch(); return w;
    }
private: QStackedWidget *pages; QList<QPushButton*> sideBtns;
    QList<std::function<QWidget*()>> builders; QVector<bool> built;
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
        results=new QListWidget(); results->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff); results->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); l->addWidget(results);
        applyStyle(this);
        auto *deb=new QTimer(this); deb->setSingleShot(true);
        connect(input,&QLineEdit::textChanged,this,[this,deb](const QString&q){
            deb->disconnect(); connect(deb,&QTimer::timeout,this,[this,q]{ fill(q); });
            deb->start(160);
        });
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
                it->setData(Qt::UserRole,"exec"); it->setData(Qt::UserRole+1,a.exec);
                it->setData(Qt::UserRole+2,a.terminal);
                results->addItem(it);
            }
        if(!q.isEmpty()){
            struct QS{QString n,c;};
            for(auto &s: QList<QS>{{"Appearance settings","ishu-shell settings"},
                    {"Network settings","ishu-shell settings"},{"About Ishu OS","ishu-shell about"},
                    {"Ishu Tasks","ishu-shell tasks"},{"Lock screen","ishu-shell lock"},
                    {"Screenshot","ishu-shell shot"},{"Keyboard shortcuts","ishu-shell shortcuts"}})
                if(s.n.contains(q,Qt::CaseInsensitive)){
                    auto *item=new QListWidgetItem(s.n);
                    item->setData(Qt::UserRole,"exec"); item->setData(Qt::UserRole+1,s.c);
                    results->addItem(item);
                }
            QDirIterator it(homeDir(), QDir::Files, QDirIterator::Subdirectories);
            int n=0, scanned=0;
            while(it.hasNext() && n<12 && scanned<6000){
                QString p=it.next(); scanned++;
                if(p.contains("/.")) continue;
                if(QFileInfo(p).fileName().contains(q,Qt::CaseInsensitive)){
                    auto *item=new QListWidgetItem(
                        QFileInfo(p).fileName()+"   —   "+QFileInfo(p).path());
                    item->setData(Qt::UserRole,"files");
                    item->setData(Qt::UserRole+1,QFileInfo(p).path());
                    results->addItem(item); n++;
                }
            }
        }
        if(results->count()) results->setCurrentRow(0);
    }
    void activate(QListWidgetItem *it){
        if(it->data(Qt::UserRole).toString()=="files")
            launchArgs("ishu-shell", {"files", it->data(Qt::UserRole+1).toString()});
        else
            launchDesktopExec(it->data(Qt::UserRole+1).toString(),
                              it->data(Qt::UserRole+2).toBool());
        animateOutClose(this);
    }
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
        auto *l=new QVBoxLayout(this); l->setContentsMargins(56,44,56,(preset()=="seven"||preset()=="eleven")?taskbarHeightCfg()+18:104); l->setSpacing(18);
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
        fill(""); show(); animateIn(this,20,260);
        activateWindow(); search->setFocus();
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.drawPixmap(0,0,blurredWallpaperScaled(size()));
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
            auto *name=plainLabel(new QLabel(a.name)); name->setAlignment(Qt::AlignCenter);
            name->setStyleSheet(QString("font-weight:600;background:transparent;color:%1;")
                .arg(darkMode()?"white":"#1c1c22"));
            cl->addWidget(name);
            connect(b,&QPushButton::clicked,this,[this,a]{ launchDesktopExec(a.exec,a.terminal); animateOutClose(this); });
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
        setWindowTitle("Ishu Files"); resize(1040,560);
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
        auto *newBtn=new QPushButton("New Folder");
        connect(newBtn,&QPushButton::clicked,this,[this]{
            if(cur=="trash") return;
            bool ok; QString name=QInputDialog::getText(this,"New Folder","Folder name:",
                QLineEdit::Normal,"New Folder",&ok);
            if(!ok) return;
            name=name.trimmed();
            QString why;
            if(!validEntryName(name,&why)){
                warnPlain(this,"New Folder",why); return;
            }
            QString dest=realPath()+"/"+name;
            if(QFileInfo::exists(dest)){
                warnPlain(this,"New Folder","Something named "+name+" already exists here.");
                return;
            }
            if(!QDir().mkdir(dest)){
                warnPlain(this,"New Folder","Could not create "+name+".");
                return;
            }
            refresh();
        });
        tools->addWidget(newBtn);
        auto *emptyBtn=new QPushButton("Empty Trash");
        connect(emptyBtn,&QPushButton::clicked,this,[this]{
            if(cur!="trash"){ go("trash"); return; }
            auto ans=QMessageBox::question(this,"Empty Trash",
                "Delete everything in Trash forever?");
            if(ans==QMessageBox::Yes){
                QDir d(realPath());
                for(auto &fi: d.entryInfoList(QDir::AllEntries|QDir::NoDotAndDotDot))
                    QProcess::execute("rm",{"-rf","--",fi.absoluteFilePath()});
                refresh(); notify("Ishu Files","Trash emptied");
            }
        });
        tools->addWidget(emptyBtn);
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
        placeWindow(this); show(); animateIn(this,14,220);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        paintGlass(p,rect().adjusted(0,0,-1,-1),0,true);
        p.fillRect(QRect(0,0,208,height()),
                   darkMode()?QColor(255,255,255,14):QColor(0,0,0,10));
        p.setPen(darkMode()?QColor(255,255,255,30):QColor(0,0,0,22));
        p.drawLine(208,0,208,height());
    }
    // A new/renamed entry must be a single path component: no slashes,
    // no "." or "..", so it can never escape the current folder.
    static bool validEntryName(const QString &name, QString *why=nullptr){
        QString n=name.trimmed();
        if(n.isEmpty()){ if(why) *why="Name cannot be empty."; return false; }
        if(n=="."||n==".."){ if(why) *why="That name is reserved."; return false; }
        if(n.contains('/')||n.contains(QChar('\0'))){
            if(why) *why="Name cannot contain a slash.";
            return false;
        }
        return true;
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
            if(fi.fileName().startsWith('.')) continue; // hidden files stay hidden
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
            auto *n=plainLabel(new QLabel(fi.fileName())); n->setAlignment(Qt::AlignCenter);
            n->setWordWrap(true);
            n->setStyleSheet("font-size:12px;font-weight:600;background:transparent;");
            l->addWidget(n);
        } else {
            auto *l=new QHBoxLayout(w); l->setContentsMargins(8,4,8,4); l->setSpacing(12);
            auto *ic=new QLabel(); ic->setPixmap(fileTile(fi,32)); l->addWidget(ic);
            auto *n=plainLabel(new QLabel(fi.fileName()));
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
            QImageReader rd(path); rd.setScaledSize(QSize(368,300));
            prevIcon->setPixmap(QPixmap::fromImage(rd.read())
                .scaled(184,150,Qt::KeepAspectRatio,Qt::SmoothTransformation));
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
            QProcess::startDetached("ishu-shell",{"viewer",path});
        else if(QStringList({"txt","md","log","sh","json","ini","conf","cpp","py"}).contains(ext))
            QProcess::startDetached("ishu-shell",{"notes",path});
        else QProcess::startDetached("xdg-open",{path});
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
            launchArgs("qterminal", {"--workdir", fi.isDir()?path:fi.path()});
        else if(sel==copy){
            QApplication::clipboard()->setText(path);
            notify("Ishu Files","Path copied");
        } else if(sel==ren){
            bool ok; QString name=QInputDialog::getText(this,"Rename","New name:",
                QLineEdit::Normal,fi.fileName(),&ok);
            if(!ok) return;
            name=name.trimmed();
            if(name==fi.fileName()) return;
            QString why;
            if(!validEntryName(name,&why)){
                warnPlain(this,"Rename",why); return;
            }
            QString dest=fi.path()+"/"+name;
            if(QFileInfo::exists(dest)){
                if(!confirmPlain(this,"Rename",
                        name+" already exists here. Replace it? This cannot be undone."))
                    return;
                bool removed=QFileInfo(dest).isDir()
                    ? QDir(dest).removeRecursively() : QFile::remove(dest);
                if(!removed){
                    warnPlain(this,"Rename","Could not replace "+name+".");
                    return;
                }
            }
            if(!QFile::rename(path,dest))
                warnPlain(this,"Rename","Could not rename to "+name+".");
            refresh();
        } else if(sel==del){
            if(cur=="trash"){
                QProcess::execute("rm",{"-rf","--",path});
            } else {
                QString trash=homeDir()+"/.local/share/Trash/files";
                QDir().mkpath(trash);
                QString dest=trash+"/"+fi.fileName();
                if(QFile::exists(dest)) dest+="-"+QString::number(QDateTime::currentSecsSinceEpoch());
                if(!QFile::rename(path,dest))
                    QProcess::execute("mv",{"--",path,dest});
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
        setWindowTitle("Ishu Notes"); resize(920,560);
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
        placeWindow(this); show(); animateIn(this,14,220);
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
        auto ans=QMessageBox::question(this,"Delete Note",
            "Delete \""+QFileInfo(curFile).baseName()+"\" forever?");
        if(ans!=QMessageBox::Yes) return;
        QFile::remove(curFile); curFile="";
        refreshList();
        if(list->count()) openNote(list->item(0)->data(Qt::UserRole).toString());
        else newNote();
        notify("Ishu Notes","Note deleted");
    }
    void scheduleSave(){
        updateStatus();
        if(!saveTimer){ saveTimer=new QTimer(this); saveTimer->setSingleShot(true);
            connect(saveTimer,&QTimer::timeout,this,[this]{ saveNow(); }); }
        saveTimer->start(700);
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
    QTextEdit *editor; QLabel *titleLbl,*status; QTimer *saveTimer=nullptr;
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
        setWindowTitle("Ishu Tasks"); resize(980,560);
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
        placeWindow(this); show(); animateIn(this,14,220);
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
        summary->setText(QString::number(procs.size())+" processes · updates automatically");
    }
    void fillTable(){
        int selPid=-1;
        if(table->currentRow()>=0 && table->item(table->currentRow(),0))
            selPid=table->item(table->currentRow(),0)->data(Qt::UserRole).toInt();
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
            if(p.pid==selPid) table->selectRow(i);
        }
    }
    void endTask(){
        int r=table->currentRow(); if(r<0) return;
        int pid=table->item(r,0)->data(Qt::UserRole).toInt();
        QString name=table->item(r,0)->text();
        if(pid==(int)getpid()){ notify("Ishu Tasks","That is this app itself"); return; }
        if(name.contains("Ishu Desktop")||name=="openbox"||name=="picom"){
            notify("Ishu Tasks","That keeps your desktop running"); return; }
        if(!confirmPlain(this,"End Task","End "+name+" now? Unsaved work in it will be lost."))
            return;
        if(pid<=1) return;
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
            if(expr.isEmpty()) return;
            double v=eval(expr);
            exprLbl->setText(expr+" =");
            expr=QString::number(v,'g',12);
            display->setText(expr);
            return;
        }
        else if(k=="±"){ if(expr.startsWith('-')) expr.remove(0,1); else expr.prepend('-'); }
        else if(k=="%"){ if(!expr.isEmpty()) expr+="÷100"; }
        else if(k=="."){
            QString tail=expr.split(QRegularExpression("[+\\-×÷]")).last();
            if(!tail.contains('.')) expr+=(tail.isEmpty()?"0.":".");
        }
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
            swElapsed=0; swBase=0; swClock.restart();
            swLbl->setText("Stopwatch  00:00.0");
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
        setWindowTitle("Ishu Viewer"); resize(900,560);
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
        for(auto &b: QList<B>{{"←",0},{"→",1},{"−",2},{"+",3},{"Fit",4},{"Set Wallpaper",5}}){
            auto *btn=new QPushButton(b.n); btn->setMinimumWidth(44);
            connect(btn,&QPushButton::clicked,this,[this,a=b.act]{
                if(a==0&&idx>0){ idx--; load(); }
                if(a==1&&idx+1<files.size()){ idx++; load(); }
                if(a==2){ zoom=qMax(0.1,zoom*0.8); render(); }
                if(a==3){ zoom=qMin(6.0,zoom*1.25); render(); }
                if(a==4){ zoom=0; render(); }
                if(a==5 && idx<files.size()){
                    writeCfg("wallpaper",files[idx]); reloadShell();
                    notify("Ishu Viewer","Wallpaper set");
                }
            });
            tools->addWidget(btn);
        }
        l->addLayout(tools);
        auto *scroll=new QScrollArea(); scroll->setWidgetResizable(true);
        img=new QLabel(); img->setAlignment(Qt::AlignCenter);
        scroll->setWidget(img); l->addWidget(scroll,1);
        applyStyle(this); load();
        placeWindow(this); show(); animateIn(this,14,220);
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
        auto *l=new QVBoxLayout(this); l->setContentsMargins(60,52,60,(preset()=="seven"||preset()=="eleven")?taskbarHeightCfg()+18:110); l->setSpacing(18);
        auto *head=new QHBoxLayout();
        auto *t=new QLabel("Overview");
        t->setStyleSheet("font-size:26px;font-weight:800;color:white;background:transparent;");
        head->addWidget(t); head->addStretch();
        int cd=currentDesktop();
        for(int i=0;i<workspacesCfg();i++){
            auto *b=new QPushButton("Desktop "+QString::number(i+1));
            b->setStyleSheet(i==cd
              ?"background:"+accentHex()+";color:white;border:none;border-radius:12px;padding:8px 16px;font-weight:700;"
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
            auto *e=new QLabel("No open windows yet.");
            e->setStyleSheet("color:white;font-size:16px;background:transparent;");
            grid->addWidget(e,0,0);
        }
        for(auto &win: wins){
            grid->addWidget(card(win),r,c);
            if(++c>=cols){ c=0; r++; }
        }
        grid->setRowStretch(r+1,1);
        applyStyle(this); show(); animateIn(this,22,260);
        activateWindow(); setFocus();
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        QLinearGradient bg(0,0,width(),height());
        bg.setColorAt(0,QColor(20,24,56)); bg.setColorAt(1,QColor(40,20,80));
        p.fillRect(rect(),bg);
        p.drawPixmap(0,0,blurredWallpaperScaled(size()));
        p.fillRect(rect(), QColor(8,8,16,196));
    }
    QWidget* card(const WinInfo &win){
        auto *w=new GlassPanel(); w->setFixedSize(356,252);
        auto *l=new QVBoxLayout(w); l->setContentsMargins(14,12,14,12); l->setSpacing(8);
        auto *head=new QHBoxLayout();
        auto *name=plainLabel(new QLabel(win.title+(win.minimized?"  (minimised)":"")));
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
            thumb->setPixmap(shot.scaled(328,178,Qt::KeepAspectRatio,Qt::FastTransformation));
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
                thumb->setPixmap(shot.scaled(110,76,Qt::KeepAspectRatio,Qt::FastTransformation));
            else thumb->setPixmap(iconPixmap("/usr/share/ishu/icons/apps.png",56));
            cl->addWidget(thumb);
            auto *name=plainLabel(new QLabel(wins[i].title)); name->setAlignment(Qt::AlignCenter);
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
              ?"background:rgba(10,132,255,70);border:2px solid "+accentHex()+";border-radius:18px;"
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
        auto *head=new QHBoxLayout();
        auto *t=new QLabel("Clipboard History"); t->setObjectName("title");
        head->addWidget(t); head->addStretch();
        auto *clearBtn=new QPushButton("Clear");
        head->addWidget(clearBtn);
        l->addLayout(head);
        auto *note=new QLabel("Kept for 24 hours on this device only.");
        note->setObjectName("muted"); l->addWidget(note);
        auto *list=new QListWidget(); l->addWidget(list,1);
        auto fill=[list]{
            list->clear();
            QList<ClipItem> items=readClipItems();  // prunes >24h entries
            writeClipItems(items);                  // rewrite pruned, 0600
            if(items.isEmpty())
                list->addItem(new QListWidgetItem("Nothing copied yet"));
            for(auto &ci: items){
                auto *it=new QListWidgetItem(ci.text.left(90).replace('\n',' '));
                it->setData(Qt::UserRole,ci.text); list->addItem(it);
            }
        };
        fill();
        connect(clearBtn,&QPushButton::clicked,this,[this,fill]{
            QFile::remove(clipPath());
            QApplication::clipboard()->clear();
            fill();
            notify("Clipboard","Clipboard history cleared");
        });
        connect(list,&QListWidget::itemClicked,this,[this](QListWidgetItem*it){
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
        auto *ver=new QLabel("Ishu OS 1.3"); ver->setObjectName("muted"); sl->addWidget(ver);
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
        user=new QLineEdit(); user->setPlaceholderText("Your name (this becomes your account name)"); l->addWidget(user);
        pass=new QLineEdit(); pass->setPlaceholderText("Password");
        pass->setEchoMode(QLineEdit::Password); l->addWidget(pass);
        pass2=new QLineEdit(); pass2->setPlaceholderText("Repeat password");
        pass2->setEchoMode(QLineEdit::Password); l->addWidget(pass2);
        log=new QTextEdit(); log->setReadOnly(true); log->setAcceptRichText(false);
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
        if(pass->text()!=pass2->text()){ QMessageBox::warning(this,"Install Ishu OS","Passwords do not match."); return; }
        QString uname=user->text().trimmed().toLower();
        if(!QRegularExpression("^[a-z][a-z0-9_-]*$").match(uname).hasMatch()){
            QMessageBox::warning(this,"Install Ishu OS",
                "Name must be one word, letters and numbers only, starting with a letter.");
            return;
        }
        user->setText(uname);
        QString mode=modeBox->currentData().toString();
        if(!confirmPlain(this,"Install Ishu OS",
            mode=="erase"
              ? "Erase EVERYTHING on "+disk+" and install Ishu OS?\nAll files and systems on this disk will be lost. This cannot be undone."
              : "Install Ishu OS alongside on "+disk+" using free space?\nYour existing system and files stay untouched."))
            return;
        installBtn->setEnabled(false); disks->setEnabled(false); modeBox->setEnabled(false);
        user->setEnabled(false); pass->setEnabled(false); pass2->setEnabled(false); progress->show();
        appendPlain(log,"Installing Ishu OS to "+disk+" ...");
        proc=new QProcess(this);
        proc->setProcessChannelMode(QProcess::MergedChannels);
        connect(proc,&QProcess::readyReadStandardOutput,this,[this]{
            appendPlain(log,QString::fromUtf8(proc->readAllStandardOutput()).trimmed());
        });
        connect(proc,&QProcess::finished,this,[this](int code,QProcess::ExitStatus){
            progress->hide();
            if(code==0){
                appendPlain(log,"\nIshu OS is installed on your disk.\nRemove the USB, then restart to use it.");
                restartBtn->show(); installBtn->hide();
            } else {
                appendPlain(log,"\nInstall failed. See messages above.");
                installBtn->setEnabled(true); disks->setEnabled(true); modeBox->setEnabled(true);
                user->setEnabled(true); pass->setEnabled(true); pass2->setEnabled(true);
            }
            notify("Install Ishu OS",code==0?"Installation finished":"Installation failed");
        });
        proc->start("sudo",{"-n","/usr/local/bin/ishu-installer-backend",
                            disk,user->text().trimmed(),"--password-stdin",modeBox->currentData().toString()});
        proc->write(pass->text().toUtf8()+"\n"); proc->closeWriteChannel();
    }
private:
    QComboBox *disks,*modeBox; QLineEdit *user,*pass,*pass2; QLabel *warnLbl;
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
    if(num<=0 || !msg || !resp) return PAM_CONV_ERR;
    *resp=(struct pam_response*)calloc(num,sizeof(struct pam_response));
    if(!*resp) return PAM_CONV_ERR;
    for(int i=0;i<num;i++){
        if(!msg[i]) continue;
        if(msg[i]->msg_style==PAM_PROMPT_ECHO_OFF)
            (*resp)[i].resp=strdup(g_lockPass.toUtf8().constData());
        else if(msg[i]->msg_style==PAM_PROMPT_ECHO_ON)
            (*resp)[i].resp=strdup("");
    }
    return PAM_SUCCESS;
}
static QString currentUserName(){
    struct passwd *pw=getpwuid(getuid());
    return (pw && pw->pw_name)? QString::fromUtf8(pw->pw_name) : QString();
}
// Lock screen and login gate share this widget. Login mode is called by
// xinitrc on installed systems only: it shows the account from
// /etc/ishu/desktop-user, authenticates with PAM, exits 0 only on
// success, and otherwise stays up. There is no autologin bypass and an
// empty password never passes. Repeated failures are rate-limited here
// and by pam_faillock if the system PAM config enables it.
// X11 limits, honestly: keyboard+mouse grabs stop casual input to other
// windows, but X11 has no secure-attention path -- a user who can switch
// VT, kill this process, or already run code as this user can bypass a
// lock screen. It is a privacy screen, not a security boundary.
class Lock : public QWidget {
public:
    explicit Lock(bool login=false): loginMode(login){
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
        QString name;
        if(loginMode){
            QFile uf("/etc/ishu/desktop-user");
            if(uf.open(QIODevice::ReadOnly))
                name=QString::fromUtf8(uf.readAll()).trimmed();
            if(!QRegularExpression("^[a-z_][a-z0-9_-]*$").match(name).hasMatch())
                name.clear();  // fail closed below, never guess an account
            loginUser=name;
        } else {
            name=currentUserName();
            if(name.isEmpty()) name="ishu";
        }
        QString displayName=name.isEmpty()? "No account set up" : name;
        auto *avatar=new QLabel();
        QPixmap av(116,116); av.fill(Qt::transparent);
        QPainter p(&av); p.setRenderHint(QPainter::Antialiasing);
        QLinearGradient g(0,0,0,116);
        g.setColorAt(0,QColor(120,180,255)); g.setColorAt(1,QColor(140,80,240));
        p.setBrush(g); p.setPen(QPen(QColor(255,255,255,120),2));
        p.drawEllipse(3,3,110,110);
        p.setPen(Qt::white);
        QFont f("Inter"); f.setPixelSize(52); f.setWeight(QFont::Bold); p.setFont(f);
        p.drawText(av.rect(),Qt::AlignCenter,displayName.left(1).toUpper());
        avatar->setPixmap(av); avatar->setAlignment(Qt::AlignCenter);
        l->addWidget(avatar);
        auto *nm=plainLabel(new QLabel(displayName)); nm->setAlignment(Qt::AlignCenter);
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
        if(loginMode && loginUser.isEmpty()){
            pass->setEnabled(false);
            msg->setText("No account is set up on this device yet");
        }
        applyStyle(this);
        show(); animateIn(this,0,520);
        activateWindow(); pass->setFocus();
        // Grab both keyboard and mouse; retry while another client holds
        // a grab, so input cannot leak to windows underneath.
        auto *grabT=new QTimer(this);
        connect(grabT,&QTimer::timeout,this,[this,grabT]{
            Display *d=xDisplay(); if(!d){ grabT->stop(); return; }
            Window win=(Window)winId();
            if(!grabbedKb)
                grabbedKb=XGrabKeyboard(d,win,True,GrabModeAsync,GrabModeAsync,
                                        CurrentTime)==GrabSuccess;
            if(!grabbedMs)
                grabbedMs=XGrabPointer(d,win,True,
                    ButtonPressMask|ButtonReleaseMask|PointerMotionMask,
                    GrabModeAsync,GrabModeAsync,win,None,CurrentTime)==GrabSuccess;
            XFlush(d);
            if(grabbedKb && grabbedMs) grabT->stop();
        });
        grabT->start(300);
        auto *t=new QTimer(this);
        connect(t,&QTimer::timeout,this,[this]{ tickClock(); });
        t->start(1000); tickClock();
    }
    void closeEvent(QCloseEvent *e) override {
        if(allowClose) e->accept(); else e->ignore();
    }
    void keyPressEvent(QKeyEvent *e) override {
        // Swallow Escape / Alt+F4 style keys; only PAM success opens this.
        if(e->key()==Qt::Key_Escape || e->key()==Qt::Key_F4) { e->accept(); return; }
        QWidget::keyPressEvent(e);
    }
    void tickClock(){
        clockLbl->setText(clockText(false));
        dateLbl->setText(QDate::currentDate().toString("dddd d MMMM"));
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        QLinearGradient bg(0,0,width(),height());
        bg.setColorAt(0,QColor(24,28,64)); bg.setColorAt(0.55,QColor(58,36,110));
        bg.setColorAt(1,QColor(10,60,110));
        p.fillRect(rect(),bg);
        p.drawPixmap(0,0,blurredWallpaperScaled(size()));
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
        // PAM only, fail closed: no shadow lookup, no sudo, and every
        // error or empty result leaves the screen locked. pam_unix checks
        // the password via its setgid unix_chkpwd helper, so this works
        // as the unprivileged user for their own account.
        QString user=loginMode? loginUser : currentUserName();
        if(user.isEmpty()){
            msg->setText(loginMode? "No account is set up on this device yet"
                                  : "Enter your password");
            shake(); return;
        }
        if(pass->text().isEmpty()){
            msg->setText("Enter your password");
            shake(); return;
        }
        g_lockPass=pass->text();
        struct pam_conv conv{pamConv,nullptr}; pam_handle_t *pamh=nullptr;
        int rc=pam_start("ishu-lock",
                         user.toUtf8().constData(),&conv,&pamh);
        if(rc==PAM_SUCCESS) rc=pam_authenticate(pamh,0);
        if(rc==PAM_SUCCESS) rc=pam_acct_mgmt(pamh,0);
        if(pamh) pam_end(pamh,rc);
        // Overwrite password copies before releasing them.
        for(int i=0;i<g_lockPass.size();i++) g_lockPass[i]=QChar('\0');
        g_lockPass.clear(); g_lockPass.squeeze();
        pass->setText(QString(pass->text().size(), QChar('*')));
        pass->clear();
        if(rc==PAM_SUCCESS){
            if(Display *d=xDisplay()){
                XUngrabKeyboard(d,CurrentTime);
                XUngrabPointer(d,CurrentTime);
                XFlush(d);
            }
            grabbedKb=grabbedMs=false;
            playSound("login");
            if(loginMode){
                // The session script continues only on this exit code.
                QApplication::exit(0);
            } else {
                allowClose=true;
                animateOutClose(this,320);
            }
        } else {
            fails++;
            msg->setText("Wrong password — try again");
            shake(); playSound("error");
            if(fails>=3){
                pass->setEnabled(false);
                QTimer::singleShot(5000,this,[this]{
                    pass->setEnabled(true); pass->setFocus();
                });
            } else pass->setFocus();
        }
    }
private:
    QLineEdit *pass; QLabel *msg,*clockLbl,*dateLbl; QWidget *pill; QPixmap bgPix; int fails=0;
    bool loginMode=false, allowClose=false; QString loginUser;
    bool grabbedKb=false, grabbedMs=false;
};

// ---------- window actions (snap / workspace / on-top / screenshot) ----------
static int snapWindow(const QString &dir){
    Window w=activeWindowId(); if(!w) return 1;
    auto scr=QApplication::primaryScreen()->geometry();
    bool tb=(preset()=="seven"||preset()=="eleven");
    int top=tb?4:barHeightCfg()+4, bottom=tb?taskbarHeightCfg()+4:100;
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
static int moveWindowToDesktop(int n){
    Window w=activeWindowId(); if(!w) return 1;
    int m=workspacesCfg()-1;
    sendClientMsg(w,"_NET_WM_DESKTOP",qBound(0,n,m),1);
    sendClientMsg(DefaultRootWindow(xDisplay()),"_NET_CURRENT_DESKTOP",qBound(0,n,m),CurrentTime);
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
        if(!cfgBool("hotCorners",true)) return;
        Display *d=xDisplay(); if(!d) return;
        Window root=DefaultRootWindow(d), child;
        int rx,ry,wx,wy; unsigned mask;
        if(!XQueryPointer(d,root,&root,&child,&rx,&ry,&wx,&wy,&mask)) return;
        auto scr=QApplication::primaryScreen()->geometry();
        QString zone;
        bool bottom=(preset()=="seven"||preset()=="eleven");
        if(!bottom && rx<=2&&ry<=2) zone="overview";
        else if(!bottom && rx>=scr.width()-3&&ry<=2) zone="search";
        else if(bottom && rx<=2&&ry>=scr.height()-3) zone="overview";
        else if(bottom && rx>=scr.width()-3&&ry>=scr.height()-3) zone="search";
        if(!zone.isEmpty() && zone!=last &&
           cooldown.elapsed()>1600){
            cooldown.restart();
            launchArgs("ishu-shell", {zone});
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
        printf("catalog=%d apps=%d dark=%d preset=%s\n",(int)catalog().size(),
               (int)desktopApps().size(),darkMode()?1:0,qPrintable(preset()));
        return QFile::exists("/usr/share/ishu/wallpaper-dark.png")?0:1;
    }
    QApplication::setAttribute(Qt::AA_DontCreateNativeWidgetSiblings);
    QPixmapCache::setCacheLimit(32768);
    QApplication app(argc,argv);
    app.setApplicationName("Ishu Desktop");
    app.setOrganizationName("Ishu");
    QFont f("Inter"); f.setPixelSize(fontCfg()); app.setFont(f);
    app.setStyleSheet(styleSheet());

    if(mode=="snap") return snapWindow(arg.isEmpty()?"left":arg);
    if(mode=="movewin") return moveWindowToDesktop(arg.toInt());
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
    if(mode=="desktop"||mode=="bar"||mode=="dock"||mode=="wallpaper"||mode=="taskbar"){
        // live-apply customization: restart shell furniture on reload signal
        auto *rt=new QTimer(&app);
        QObject::connect(rt,&QTimer::timeout,&app,[mode]{
            if(reloadFlag){ reloadFlag=0;
                QProcess::startDetached("ishu-shell",{mode});
                QApplication::quit();
            }
        });
        rt->start(220);
    }
    if(mode=="desktop"){
        // Session-start restore of persisted settings that do not survive
        // a restart by themselves.
        applySavedDisplayScale();
        applyTouchpadCfg(true);
        if(QFile::exists(cfgDir()+"/soundVol")) applySoundVolume(soundVolCfg());
        keep.append(new Wallpaper());
        if(preset()=="seven"||preset()=="eleven") keep.append(new Taskbar());
        else { keep.append(new Bar()); keep.append(new Dock()); }
        new Corners();
        if(readCfg("welcomed","")!="yes")
            QTimer::singleShot(1600,&app,[]{ new Welcome(); });
    }
    else if(mode=="taskbar") keep.append(new Taskbar());
    else if(mode=="bar") keep.append(new Bar());
    else if(mode=="dock") keep.append(new Dock());
    else if(mode=="wallpaper") keep.append(new Wallpaper());
    else if(mode=="store") keep.append(new Store());
    else if(mode=="settings") keep.append(new Settings(false,arg));
    else if(mode=="about") keep.append(new Settings(true));
    else if(mode=="search") keep.append(new Search());
    else if(mode=="apps") keep.append(new Apps());
    else if(mode=="installer") keep.append(new Installer());
    else if(mode=="lock") keep.append(new Lock(false));
    else if(mode=="login") keep.append(new Lock(true));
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
        fprintf(stderr,"usage: ishu-shell desktop|taskbar|store|settings|files|notes|tasks|"
                       "search|apps|overview|switcher|lock|login|installer|calc|clock|viewer|"
                       "clip|shortcuts|welcome|notify|shot|snap|workspace|ontop\n");
        return 2;
    }
    return app.exec();
}
