#include "app_bridge.hpp"
#include <QDir>
#include <QUrl>

AppBridge::AppBridge(const QString& dataDir, const QString& translationsDir, const QString& appBinaryPath, QObject* parent)
    : QObject(parent),
      dataDir_(dataDir),
      appBinaryPath_(appBinaryPath),
      store_(dataDir.toStdString()) {
  QDir().mkpath(dataDir_);
  store_.load();
  i18n_.load_directory(translationsDir.toStdString());
  themeManager_.load_from_file((dataDir_ + "/themes.cfg").toStdString());
  settings_.load_from_file((dataDir_ + "/desktop.ini").toStdString());
  i18n_.set_language(settings_.language);
}

QVariantMap AppBridge::toVariantMap(const arke::ThemeConfig& t) {
  return {
      {"id", QString::fromStdString(t.id)},
      {"family", QString::fromStdString(t.family)},
      {"name", QString::fromStdString(t.name)},
      {"variant", t.variant == arke::ThemeVariant::Light ? QStringLiteral("light") : QStringLiteral("dark")},
      {"bg", QString::fromStdString(t.bg)},
      {"bg2", QString::fromStdString(t.bg2)},
      {"fg", QString::fromStdString(t.fg)},
      {"fgMuted", QString::fromStdString(t.fg_muted)},
      {"accent", QString::fromStdString(t.accent)},
      {"line", QString::fromStdString(t.line)},
      {"isCustom", t.is_custom},
      {"isEdited", t.is_edited},
  };
}

arke::ThemeConfig AppBridge::fromVariantMap(const QVariantMap& m) {
  arke::ThemeConfig t;
  t.id = m.value("id").toString().toStdString();
  t.family = m.value("family").toString().toStdString();
  t.name = m.value("name").toString().toStdString();
  t.variant = m.value("variant").toString() == "light" ? arke::ThemeVariant::Light : arke::ThemeVariant::Dark;
  t.bg = m.value("bg").toString().toStdString();
  t.bg2 = m.value("bg2").toString().toStdString();
  t.fg = m.value("fg").toString().toStdString();
  t.fg_muted = m.value("fgMuted").toString().toStdString();
  t.accent = m.value("accent").toString().toStdString();
  t.line = m.value("line").toString().toStdString();
  t.is_custom = m.value("isCustom").toBool();
  t.is_edited = m.value("isEdited").toBool();
  return t;
}

QVariantMap AppBridge::activeThemeMap() const {
  return toVariantMap(themeManager_.active_theme());
}

QVariantList AppBridge::allThemesList() const {
  QVariantList list;
  for (const auto& th : themeManager_.all_themes()) {
    list.append(toVariantMap(th));
  }
  return list;
}

QVariantList AppBridge::memoriesList() const {
  QVariantList list;
  for (const auto& m : store_.memories()) {
    QVariantList replies;
    for (const auto& r : m.replies) {
      replies.append(QVariantMap{
          {"id", QString::fromStdString(r.id)},
          {"content", QString::fromStdString(r.content)},
          {"timestamp", QString::fromStdString(r.timestamp)},
          {"layer", r.layer},
          {"parentReplyId", QString::fromStdString(r.parent_reply_id)},
      });
    }
    list.append(QVariantMap{
        {"id", QString::fromStdString(m.id)},
        {"photoPath", QString::fromStdString(m.photo_path)},
        {"story", QString::fromStdString(m.story)},
        {"mood", QString::fromStdString(m.mood)},
        {"locationName", m.has_location ? QString::fromStdString(m.location.name) : QString()},
        {"dateAdded", QString::fromStdString(m.date_added)},
        {"timesViewed", m.times_viewed},
        {"replies", replies},
    });
  }
  return list;
}

QVariantList AppBridge::moodsList() const {
  QVariantList list;
  for (const auto& md : store_.all_moods()) {
    list.append(QVariantMap{
        {"value", QString::fromStdString(md.value)},
        {"label", QString::fromStdString(md.label)},
        {"color", QString::fromStdString(md.color_hex)},
        {"emoji", QString::fromStdString(md.emoji)},
        {"isCustom", md.is_custom},
    });
  }
  return list;
}

QVariantList AppBridge::languagesList() const {
  QVariantList list;
  for (const auto& l : arke::I18nCatalog::supported_languages()) {
    list.append(QVariantMap{
        {"code", QString::fromStdString(l.code)},
        {"nativeName", QString::fromStdString(l.native_name)},
        {"shortCode", QString::fromStdString(l.short_code)},
        {"isRtl", l.is_rtl},
    });
  }
  return list;
}

QString AppBridge::t(const QString& key) const {
  return QString::fromStdString(i18n_.translate(key.toStdString()));
}

void AppBridge::saveSettingsAndApplyStartup() {
  settings_.save_to_file((dataDir_ + "/desktop.ini").toStdString());
  arke::apply_os_startup_registration(settings_, appBinaryPath_.toStdString());
  emit settingsChanged();
}

void AppBridge::setLanguage(const QString& code) {
  if (i18n_.set_language(code.toStdString())) {
    settings_.language = code.toStdString();
    saveSettingsAndApplyStartup();
    emit languageChanged();
  }
}

void AppBridge::setRunAtStartup(bool enabled) {
  settings_.set_run_at_startup(enabled);
  saveSettingsAndApplyStartup();
}

void AppBridge::setRunAtStartupInTray(bool enabled) {
  settings_.set_run_at_startup_in_tray(enabled);
  saveSettingsAndApplyStartup();
}

void AppBridge::setCloseToTray(bool enabled) {
  settings_.set_close_to_tray(enabled);
  saveSettingsAndApplyStartup();
}

void AppBridge::addMemory(const QString& photoUrlOrPath, const QString& story, const QString& mood, const QString& locationName) {
  QUrl url(photoUrlOrPath);
  const QString local = url.isLocalFile() ? url.toLocalFile() : photoUrlOrPath;
  store_.add_memory(local.toStdString(), story.toStdString(), mood.toStdString(), locationName.toStdString());
  emit memoriesChanged();
}

void AppBridge::updateMemory(const QString& id, const QString& photoPath, const QString& story, const QString& mood, const QString& locationName) {
  QUrl url(photoPath);
  const QString local = url.isLocalFile() ? url.toLocalFile() : photoPath;
  store_.update_memory(id.toStdString(), local.toStdString(), story.toStdString(), mood.toStdString(), locationName.toStdString());
  emit memoriesChanged();
}

void AppBridge::deleteMemory(const QString& id) {
  store_.delete_memory(id.toStdString());
  emit memoriesChanged();
}

void AppBridge::incrementViews(const QString& id) {
  store_.increment_views(id.toStdString());
  emit memoriesChanged();
}

void AppBridge::addReply(const QString& memoryId, const QString& content, const QString& parentReplyId) {
  store_.add_reply(memoryId.toStdString(), content.toStdString(), parentReplyId.toStdString());
  emit memoriesChanged();
}

void AppBridge::deleteReply(const QString& memoryId, const QString& replyId) {
  store_.delete_reply(memoryId.toStdString(), replyId.toStdString());
  emit memoriesChanged();
}

void AppBridge::addCustomMood(const QString& label, const QString& colorHex, const QString& emoji) {
  store_.add_custom_mood(label.toStdString(), colorHex.toStdString(), emoji.toStdString());
  emit memoriesChanged();
}

void AppBridge::resetArchive() {
  store_.clear_all();
  emit memoriesChanged();
}

void AppBridge::applyThemePreview(const QVariantMap& themeMap) {
  themeManager_.apply_preview(fromVariantMap(themeMap));
  emit themeChanged();
}

void AppBridge::saveTheme(const QVariantMap& themeMap) {
  themeManager_.save_theme(fromVariantMap(themeMap));
  themeManager_.save_to_file((dataDir_ + "/themes.cfg").toStdString());
  emit themeChanged();
}

void AppBridge::applyAndSaveTheme(const QVariantMap& themeMap) {
  themeManager_.apply_and_save(fromVariantMap(themeMap));
  themeManager_.save_to_file((dataDir_ + "/themes.cfg").toStdString());
  emit themeChanged();
}

QVariantMap AppBridge::createCustomTheme(const QString& name, const QString& variant, const QVariantMap& seedMap) {
  auto seed = fromVariantMap(seedMap);
  auto created = themeManager_.create_custom_theme(
      name.toStdString(),
      variant == "light" ? arke::ThemeVariant::Light : arke::ThemeVariant::Dark,
      &seed);
  themeManager_.save_to_file((dataDir_ + "/themes.cfg").toStdString());
  emit themeChanged();
  return toVariantMap(created);
}

QVariantMap AppBridge::duplicateTheme(const QVariantMap& sourceMap) {
  auto dup = themeManager_.duplicate_theme(fromVariantMap(sourceMap));
  themeManager_.save_to_file((dataDir_ + "/themes.cfg").toStdString());
  emit themeChanged();
  return toVariantMap(dup);
}

void AppBridge::deleteCustomTheme(const QString& id) {
  themeManager_.delete_custom_theme(id.toStdString());
  themeManager_.save_to_file((dataDir_ + "/themes.cfg").toStdString());
  emit themeChanged();
}

void AppBridge::resetPresetTheme(const QString& id) {
  themeManager_.reset_preset(id.toStdString());
  themeManager_.save_to_file((dataDir_ + "/themes.cfg").toStdString());
  emit themeChanged();
}
