#pragma once
#include "../core/archive_store.hpp"
#include "../core/desktop_settings.hpp"
#include "../core/i18n.hpp"
#include "../core/themes.hpp"
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

class AppBridge : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantMap activeTheme READ activeThemeMap NOTIFY themeChanged)
  Q_PROPERTY(QVariantList allThemes READ allThemesList NOTIFY themeChanged)
  Q_PROPERTY(QVariantList memories READ memoriesList NOTIFY memoriesChanged)
  Q_PROPERTY(QVariantList moods READ moodsList NOTIFY memoriesChanged)
  Q_PROPERTY(QVariantList languages READ languagesList CONSTANT)
  Q_PROPERTY(QString currentLanguage READ currentLanguage NOTIFY languageChanged)
  Q_PROPERTY(bool isRtl READ isRtl NOTIFY languageChanged)
  Q_PROPERTY(bool runAtStartup READ runAtStartup WRITE setRunAtStartup NOTIFY settingsChanged)
  Q_PROPERTY(bool runAtStartupInTray READ runAtStartupInTray WRITE setRunAtStartupInTray NOTIFY settingsChanged)
  Q_PROPERTY(bool closeToTray READ closeToTray WRITE setCloseToTray NOTIFY settingsChanged)
  Q_PROPERTY(QString aboutAttribution READ aboutAttribution CONSTANT)

 public:
  explicit AppBridge(const QString& dataDir, const QString& translationsDir, const QString& appBinaryPath, QObject* parent = nullptr);

  QVariantMap activeThemeMap() const;
  QVariantList allThemesList() const;
  QVariantList memoriesList() const;
  QVariantList moodsList() const;
  QVariantList languagesList() const;

  QString currentLanguage() const { return QString::fromStdString(i18n_.current_language()); }
  bool isRtl() const { return i18n_.current_is_rtl(); }
  bool runAtStartup() const { return settings_.run_at_startup; }
  bool runAtStartupInTray() const { return settings_.run_at_startup_in_tray; }
  bool closeToTray() const { return settings_.close_to_tray; }
  QString aboutAttribution() const {
    return QStringLiteral("designed by Mohsen Jafari(mh3n.com) from Dahgan(Dahgan.com). with the help of Parsegan(parsegan.com) brand identity designs.");
  }

  const arke::DesktopSettings& desktopSettings() const { return settings_; }

  Q_INVOKABLE QString t(const QString& key) const;
  Q_INVOKABLE void setLanguage(const QString& code);

  Q_INVOKABLE void setRunAtStartup(bool enabled);
  Q_INVOKABLE void setRunAtStartupInTray(bool enabled);
  Q_INVOKABLE void setCloseToTray(bool enabled);

  Q_INVOKABLE void addMemory(const QString& photoUrlOrPath, const QString& story, const QString& mood, const QString& locationName);
  Q_INVOKABLE void updateMemory(const QString& id, const QString& photoPath, const QString& story, const QString& mood, const QString& locationName);
  Q_INVOKABLE void deleteMemory(const QString& id);
  Q_INVOKABLE void incrementViews(const QString& id);
  Q_INVOKABLE void addReply(const QString& memoryId, const QString& content, const QString& parentReplyId = QString());
  Q_INVOKABLE void deleteReply(const QString& memoryId, const QString& replyId);
  Q_INVOKABLE void addCustomMood(const QString& label, const QString& colorHex, const QString& emoji);
  Q_INVOKABLE void resetArchive();

  Q_INVOKABLE void applyThemePreview(const QVariantMap& themeMap);
  Q_INVOKABLE void saveTheme(const QVariantMap& themeMap);
  Q_INVOKABLE void applyAndSaveTheme(const QVariantMap& themeMap);
  Q_INVOKABLE QVariantMap createCustomTheme(const QString& name, const QString& variant, const QVariantMap& seedMap);
  Q_INVOKABLE QVariantMap duplicateTheme(const QVariantMap& sourceMap);
  Q_INVOKABLE void deleteCustomTheme(const QString& id);
  Q_INVOKABLE void resetPresetTheme(const QString& id);

 signals:
  void themeChanged();
  void memoriesChanged();
  void languageChanged();
  void settingsChanged();

 private:
  QString dataDir_;
  QString appBinaryPath_;
  arke::ArchiveStore store_;
  arke::ThemeManager themeManager_;
  arke::DesktopSettings settings_;
  arke::I18nCatalog i18n_;

  static QVariantMap toVariantMap(const arke::ThemeConfig& t);
  static arke::ThemeConfig fromVariantMap(const QVariantMap& m);
  void saveSettingsAndApplyStartup();
};
