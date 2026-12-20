#include "mainwindow.h"
#include <DApplication>
#include <DWidgetUtil>
#include <QDebug>
#include <widget.h>
#include <fstream>
#include <QMessageBox>
#include <QNetworkInterface>
#include <QList>
#include <DMainWindow>
#include <QFile>
#include <QDir>
#include <QApplication>
#include <QCursor>
#include <QScreen>
#include <QWindow>

#include <bernese/window_effects.h>

#include "config.h"
#include "sblconfig.h"

DWIDGET_USE_NAMESPACE

namespace {

// Wayland 不允许客户端摆放自己的顶层窗口；GXDE 的合成器提供
// org_kde_plasma_shell，gxde-bernese 封装了它的 set_position。
// X11 下仍然直接 move。
void centerWindowOnScreen(QWidget *window)
{
    if (!window) {
        return;
    }

    QScreen *screen = QGuiApplication::screenAt(QCursor::pos());
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    if (!screen) {
        return;
    }

    const QRect area = screen->availableGeometry();
    if (area.isEmpty()) {
        return;
    }

    const QPoint position = area.center()
            - QPoint(window->width() / 2, window->height() / 2);

    if (QGuiApplication::platformName().toLower().contains(QLatin1String("wayland"))) {
        if (!window->windowHandle()) {
            window->winId();
        }
        if (QWindow *handle = window->windowHandle()) {
            bernese::window_effects::SetWindowPosition(handle, position);
        }
        return;
    }

    window->move(position);
}

// QMessageBox::critical() 的静态版本没法在窗口显示后再摆位置，
// 这里手动构造，先 show 再居中。
int showCenteredMessageBox(QMessageBox::Icon icon, const QString &title, const QString &text,
                           QMessageBox::StandardButtons buttons = QMessageBox::Ok,
                           QMessageBox::StandardButton defaultButton = QMessageBox::NoButton,
                           QWidget *parent = nullptr)
{
    QMessageBox box(icon, title, text, buttons, parent);
    if (defaultButton != QMessageBox::NoButton) {
        box.setDefaultButton(defaultButton);
    }
    box.show();
    centerWindowOnScreen(&box);
    return box.exec();
}

} // namespace

int main(int argc, char *argv[])
{
    DApplication::loadDXcbPlugin();
    DApplication a(argc, argv);
    a.loadTranslator();
    a.setOrganizationName("GXDE OS");
    a.setApplicationVersion(DApplication::buildVersion(APP_VERSION));
    a.setApplicationAcknowledgementPage("https://gitee.com/GXDE-OS/gxde-sendbylan");
    // 修复关于图标不显示的问题
    a.setProductIcon(QIcon(PATH_ICON));
    a.setProductName(MAIN_TITLE);
    a.setApplicationDescription("GXDE Sendbylan is a super cool and convenient tool for sharing your files by on click \nSpecial thank to Maicss");
    a.setApplicationName(MAIN_TITLE);

    DMainWindow tempWindow;

    if (argc < 2) {
        showCenteredMessageBox(QMessageBox::Critical, "用法错误",
                               "用法: 程序名 <文件夹路径>\n请提供一个有效的文件夹路径作为参数。");
        return 0;
    }

    SBL::configDir();

    std::fstream lock;
    lock.open(SBL_LAUNCHER_SCRIPT, std::ios::in);
    if (lock) {
        if (showCenteredMessageBox(QMessageBox::Critical, "无法打开",
                                   "我们无法同时分享多个文件夹！\n如果您确信现在并没有运行其他分享，您可以点击忽略来忽略该警告",
                                   QMessageBox::Close | QMessageBox::Ignore,
                                   QMessageBox::Close) == QMessageBox::Ignore) {
            QFile::remove(SBL_LAUNCHER_SCRIPT);
        } else {
            return 0;
        }
    }

    const QString folderPath = QString::fromLocal8Bit(argv[1]);

    if (SBL::preferredAddress().isEmpty()) {
        system("notify-send \"您可能没有接入局域网，请检查网络情况。\" --icon=3");
        return 0;
    }

    // 默认端口被占用时依次往后尝试，达到尝试上限仍不可用则报错
    QString portError;
    if (!SBL::ensurePort(&portError)) {
        const QString warning = SBL::warningText();
        if (!warning.isEmpty() && !portError.contains(warning))
            portError += QLatin1Char('\n') + warning;
        showCenteredMessageBox(QMessageBox::Critical, "无法启动共享", portError);
        return 0;
    }

    // 启动脚本由主窗口负责执行（见 widget.cpp），这里先按当前设置写好
    SBL::writeLauncherScript(folderPath);

    MainWindow w(folderPath);
    w.show();
    centerWindowOnScreen(&w);

    return a.exec();
}
