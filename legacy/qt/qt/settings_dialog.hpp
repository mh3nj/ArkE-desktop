#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextStream>
#include <QVBoxLayout>
#include <functional>

#include "../../../src/core/i18n_data.hpp"
#include "../../../src/core/vault_store.hpp"

namespace arke_qt {

inline void syncLinuxAutostart(const arke::StartupSettings& s) {
  QString autostartDir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/autostart";
  QDir().mkpath(autostartDir);
  QString desktopFile = autostartDir + "/ark-e.desktop";

  if (!s.runAtStartup && !s.runAtStartupInTray) {
    QFile::remove(desktopFile);
    return;
  }

  QString exe = QCoreApplication::applicationFilePath();
  QString execLine = s.runAtStartupInTray ? ("\"" + exe + "\" --tray") : ("\"" + exe + "\"");
  QFile f(desktopFile);
  if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
    QTextStream out(&f);
    out << "[Desktop Entry]\n"
        << "Type=Application\n"
        << "Name=ARK-E\n"
        << "Comment=Personal Offline Memory Archive\n"
        << "Exec=" << execLine << "\n"
        << "Icon=ark-e\n"
        << "Terminal=false\n"
        << "Categories=Utility;\n"
        << "X-GNOME-Autostart-enabled=true\n";
  }
}

class SettingsDialog : public QDialog {
  Q_OBJECT
public:
  SettingsDialog(arke::VaultStore& store,
                 std::function<void()> onLanguageChanged,
                 std::function<void()> onArchiveChanged,
                 QWidget* parent = nullptr)
      : QDialog(parent),
        store_(store),
        onLanguageChanged_(std::move(onLanguageChanged)),
        onArchiveChanged_(std::move(onArchiveChanged)) {
    const std::string lang = store_.language();
    setWindowTitle(QString::fromStdString(arke::tr(lang, "atlas.options")));
    setMinimumWidth(460);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 20, 20, 20);
    root->setSpacing(14);

    auto* langCard = new QFrame(this);
    langCard->setObjectName("Card");
    auto* ll = new QVBoxLayout(langCard);
    ll->setContentsMargins(14, 14, 14, 14);
    ll->setSpacing(8);
    auto* langLbl = new QLabel(QString::fromStdString(arke::tr(lang, "app.language")), langCard);
    langLbl->setObjectName("MutedLabel");
    auto* langCombo = new QComboBox(langCard);
    int curIdx = 0;
    const auto& langs = arke::supportedLanguages();
    for (size_t i = 0; i < langs.size(); ++i) {
      langCombo->addItem(QString::fromStdString(langs[i].nativeName + " (" + langs[i].shortCode + ")"),
                         QString::fromStdString(langs[i].code));
      if (langs[i].code == lang) curIdx = static_cast<int>(i);
    }
    langCombo->setCurrentIndex(curIdx);
    connect(langCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, langCombo]() {
      std::string code = langCombo->currentData().toString().toStdString();
      if (code != store_.language()) {
        store_.setLanguage(code);
        if (onLanguageChanged_) onLanguageChanged_();
      }
    });
    ll->addWidget(langLbl);
    ll->addWidget(langCombo);
    root->addWidget(langCard);

    auto* trayCard = new QFrame(this);
    trayCard->setObjectName("Card");
    auto* tl = new QVBoxLayout(trayCard);
    tl->setContentsMargins(14, 14, 14, 14);
    tl->setSpacing(8);
    auto* trayTitle = new QLabel("Startup & System Tray", trayCard);
    trayTitle->setObjectName("MutedLabel");
    tl->addWidget(trayTitle);

    auto s = store_.startupSettings();
    cbStartup_ = new QCheckBox("a. Run at startup", trayCard);
    cbStartupTray_ = new QCheckBox("b. Run at startup in tray", trayCard);
    cbCloseTray_ = new QCheckBox("c. Close to tray", trayCard);

    cbStartup_->setChecked(s.runAtStartup);
    cbStartupTray_->setChecked(s.runAtStartupInTray);
    cbCloseTray_->setChecked(s.closeToTray);

    connect(cbStartup_, &QCheckBox::toggled, this, [this](bool on) {
      if (on && cbStartupTray_->isChecked()) {
        cbStartupTray_->blockSignals(true);
        cbStartupTray_->setChecked(false);
        cbStartupTray_->blockSignals(false);
      }
      persistStartup();
    });
    connect(cbStartupTray_, &QCheckBox::toggled, this, [this](bool on) {
      if (on && cbStartup_->isChecked()) {
        cbStartup_->blockSignals(true);
        cbStartup_->setChecked(false);
        cbStartup_->blockSignals(false);
      }
      persistStartup();
    });
    connect(cbCloseTray_, &QCheckBox::toggled, this, [this](bool) { persistStartup(); });

    tl->addWidget(cbStartup_);
    tl->addWidget(cbStartupTray_);
    tl->addWidget(cbCloseTray_);
    root->addWidget(trayCard);

    auto* vaultCard = new QFrame(this);
    vaultCard->setObjectName("Card");
    auto* vl = new QVBoxLayout(vaultCard);
    vl->setContentsMargins(14, 14, 14, 14);
    vl->setSpacing(8);
    auto* vaultTitle = new QLabel("Offline Vault (" + QString::fromStdString(store_.rootDir().string()) + ")", vaultCard);
    vaultTitle->setObjectName("MutedLabel");
    vaultTitle->setWordWrap(true);
    vl->addWidget(vaultTitle);

    auto* zipRow = new QHBoxLayout();
    auto* expBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "app.exportArchive")), vaultCard);
    connect(expBtn, &QPushButton::clicked, this, [this, lang]() {
      QString path = QFileDialog::getSaveFileName(this, "Export Archive", "arke-archive.arke", "ARK-E Archive (*.arke *.zip)");
      if (path.isEmpty()) return;
      try {
        store_.exportArchiveZip(path.toStdString());
        QMessageBox::information(this, "ARK-E", QString::fromStdString(arke::tr(lang, "app.toasts.archiveExported")));
      } catch (const std::exception& e) {
        QMessageBox::warning(this, "ARK-E", e.what());
      }
    });

    auto* impBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "app.importArchive")), vaultCard);
    connect(impBtn, &QPushButton::clicked, this, [this, lang]() {
      QString path = QFileDialog::getOpenFileName(this, "Import Archive", QString(), "ARK-E Archive (*.arke *.zip)");
      if (path.isEmpty()) return;
      try {
        store_.importArchiveZip(path.toStdString());
        if (onArchiveChanged_) onArchiveChanged_();
        QMessageBox::information(this, "ARK-E", QString::fromStdString(arke::tr(lang, "app.toasts.archiveImported")));
      } catch (const std::exception& e) {
        QMessageBox::warning(this, "ARK-E", e.what());
      }
    });
    zipRow->addWidget(expBtn);
    zipRow->addWidget(impBtn);
    vl->addLayout(zipRow);

    auto* resetBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "app.resetArchive")), vaultCard);
    resetBtn->setObjectName("DangerBtn");
    connect(resetBtn, &QPushButton::clicked, this, [this, lang]() {
      auto ans = QMessageBox::question(this, "ARK-E", QString::fromStdString(arke::tr(lang, "app.confirmResetArchive")));
      if (ans == QMessageBox::Yes) {
        store_.resetArchive();
        if (onArchiveChanged_) onArchiveChanged_();
      }
    });
    vl->addWidget(resetBtn);
    root->addWidget(vaultCard);

    auto* closeBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "app.themeStudio.close")), this);
    closeBtn->setObjectName("PrimaryBtn");
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    root->addWidget(closeBtn, 0, Qt::AlignRight);
  }

private:
  arke::VaultStore& store_;
  std::function<void()> onLanguageChanged_;
  std::function<void()> onArchiveChanged_;
  QCheckBox* cbStartup_ = nullptr;
  QCheckBox* cbStartupTray_ = nullptr;
  QCheckBox* cbCloseTray_ = nullptr;

  void persistStartup() {
    arke::StartupSettings next;
    next.runAtStartup = cbStartup_->isChecked();
    next.runAtStartupInTray = cbStartupTray_->isChecked();
    next.closeToTray = cbCloseTray_->isChecked();
    next.enforceMutualExclusion();
    store_.setStartupSettings(next);
    syncLinuxAutostart(next);
  }
};

} // namespace arke_qt
