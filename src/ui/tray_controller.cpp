#include "tray_controller.hpp"
#include <QApplication>
#include <QCloseEvent>
#include <QIcon>

TrayController::TrayController(AppBridge* bridge, QWindow* mainWindow, QObject* parent)
    : QObject(parent), bridge_(bridge), mainWindow_(mainWindow) {
  if (mainWindow_) {
    mainWindow_->installEventFilter(this);
  }

  trayIcon_ = new QSystemTrayIcon(QIcon(":/assets/logo.svg"), this);
  trayIcon_->setToolTip(QStringLiteral("ARK-E"));

  auto* menu = new QMenu();
  auto* openAction = menu->addAction(QStringLiteral("Open ARK-E"));
  auto* quitAction = menu->addAction(QStringLiteral("Quit"));

  connect(openAction, &QAction::triggered, this, &TrayController::showWindow);
  connect(quitAction, &QAction::triggered, this, &TrayController::quitApp);
  connect(trayIcon_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
    if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
      if (mainWindow_ && mainWindow_->isVisible()) {
        hideToTray();
      } else {
        showWindow();
      }
    }
  });

  trayIcon_->setContextMenu(menu);
  trayIcon_->show();
}

bool TrayController::eventFilter(QObject* obj, QEvent* event) {
  if (obj == mainWindow_ && event->type() == QEvent::Close && !forceQuit_) {
    if (bridge_->closeToTray() && QSystemTrayIcon::isSystemTrayAvailable()) {
      event->ignore();
      hideToTray();
      return true;
    }
  }
  return QObject::eventFilter(obj, event);
}

void TrayController::showWindow() {
  if (!mainWindow_) return;
  mainWindow_->show();
  mainWindow_->raise();
  mainWindow_->requestActivate();
}

void TrayController::hideToTray() {
  if (mainWindow_) {
    mainWindow_->hide();
  }
}

void TrayController::quitApp() {
  forceQuit_ = true;
  QApplication::quit();
}
