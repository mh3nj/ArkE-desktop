#include <QApplication>
#include <QDir>
#include <QIcon>
#include <QLockFile>
#include <QStandardPaths>
#include <QStringList>

#include "../../../src/core/vault_store.hpp"
#include "main_window.hpp"

int main(int argc, char* argv[]) {
  QApplication app(argc, argv);
  app.setApplicationName("ArkE");
  app.setOrganizationName("Dahgan");
  app.setApplicationVersion("1.0.0");
  app.setWindowIcon(QIcon(":/assets/logo_icon.png"));
  app.setQuitOnLastWindowClosed(false);

  QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  if (dataDir.isEmpty()) {
    dataDir = QDir::homePath() + "/.local/share/ArkE";
  }
  QDir().mkpath(dataDir);

  QLockFile lock(dataDir + "/arke.lock");
  if (!lock.tryLock(100)) {
    return 0;
  }

  arke::VaultStore store(arke::fs::path(dataDir.toStdString()));

  // Sync autostart entry on launch to keep Exec flags accurate
  arke_qt::syncLinuxAutostart(store.startupSettings());

  arke_qt::MainWindow window(store);

  bool startInTray = false;
  for (int i = 1; i < argc; ++i) {
    QString arg = QString::fromLocal8Bit(argv[i]);
    if (arg == "--tray" || arg == "--minimized") {
      startInTray = true;
    }
  }
  if (!startInTray && store.startupSettings().runAtStartupInTray) {
    // Only auto-hide on launch if explicitly invoked via --tray, keeping manual launches visible
  }

  if (startInTray && QSystemTrayIcon::isSystemTrayAvailable()) {
    window.hide();
  } else {
    window.show();
  }

  int rc = app.exec();
  window.setForceQuit(true);
  return rc;
}
