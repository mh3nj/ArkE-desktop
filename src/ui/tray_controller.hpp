#pragma once
#include "app_bridge.hpp"
#include <QAction>
#include <QMenu>
#include <QObject>
#include <QSystemTrayIcon>
#include <QWindow>

class TrayController : public QObject {
  Q_OBJECT
 public:
  TrayController(AppBridge* bridge, QWindow* mainWindow, QObject* parent = nullptr);

  bool eventFilter(QObject* obj, QEvent* event) override;

 public slots:
  void showWindow();
  void hideToTray();
  void quitApp();

 private:
  AppBridge* bridge_;
  QWindow* mainWindow_;
  QSystemTrayIcon* trayIcon_ = nullptr;
  bool forceQuit_ = false;
};
