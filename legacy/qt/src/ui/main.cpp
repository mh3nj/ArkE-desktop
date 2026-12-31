#include "app_bridge.hpp"
#include "tray_controller.hpp"
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QStandardPaths>
#include <QWindow>

static QString ensureTranslationsOnDisk(const QString& dataDir, const QString& exeDir) {
  const QString adjacent = exeDir + QStringLiteral("/assets/translations");
  if (QDir(adjacent).exists() && QFile::exists(adjacent + QStringLiteral("/en.json"))) {
    return adjacent;
  }
  const QString cached = dataDir + QStringLiteral("/translations");
  QDir().mkpath(cached);
  const QDir qrcDir(QStringLiteral(":/assets/translations"));
  for (const QString& entry : qrcDir.entryList(QDir::Files)) {
    const QString dest = cached + QLatin1Char('/') + entry;
    QFile::remove(dest);
    QFile::copy(QStringLiteral(":/assets/translations/") + entry, dest);
  }
  return cached;
}

int main(int argc, char* argv[]) {
  QApplication app(argc, argv);
  app.setApplicationName(QStringLiteral("ARK-E"));
  app.setOrganizationName(QStringLiteral("Dahgan"));
  app.setApplicationDisplayName(QStringLiteral("ARK-E"));
  app.setApplicationVersion(QStringLiteral(ARKE_APP_VERSION));
  app.setQuitOnLastWindowClosed(false);
  app.setWindowIcon(QIcon(":/assets/logo.svg"));
  QQuickStyle::setStyle(QStringLiteral("Basic"));

  const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  QDir().mkpath(dataDir);
  const QString translationsDir = ensureTranslationsOnDisk(dataDir, QCoreApplication::applicationDirPath());

  AppBridge bridge(dataDir, translationsDir, QCoreApplication::applicationFilePath());

  QQmlApplicationEngine engine;
  engine.rootContext()->setContextProperty(QStringLiteral("bridge"), &bridge);
  engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
  if (engine.rootObjects().isEmpty()) {
    return 1;
  }

  auto* window = qobject_cast<QWindow*>(engine.rootObjects().first());
  TrayController tray(&bridge, window);

  if (bridge.desktopSettings().should_start_hidden_in_tray(argc, argv)) {
    tray.hideToTray();
  } else if (window) {
    window->show();
  }

  return app.exec();
}
