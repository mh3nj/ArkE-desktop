#pragma once

#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QStyle>
#include <QVBoxLayout>
#include <functional>

#include "../../../src/core/i18n_data.hpp"
#include "../../../src/core/vault_store.hpp"
#include "theme_qss.hpp"

namespace arke_qt {

class ThemeStudioDialog : public QDialog {
  Q_OBJECT
public:
  ThemeStudioDialog(arke::VaultStore& store, std::function<void()> onThemeChanged, QWidget* parent = nullptr)
      : QDialog(parent), store_(store), onThemeChanged_(std::move(onThemeChanged)) {
    const std::string lang = store_.language();
    setWindowTitle(QString::fromStdString(arke::tr(lang, "app.themeStudio.title")));
    resize(920, 620);

    draft_ = store_.activeTheme();
    selectedId_ = draft_.id;

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(12);

    auto* hdr = new QHBoxLayout();
    auto* titleCol = new QVBoxLayout();
    auto* hTitle = new QLabel(QString::fromStdString(arke::tr(lang, "app.themeStudio.title")), this);
    QFont tf = hTitle->font(); tf.setPointSize(14); tf.setBold(true); hTitle->setFont(tf);
    auto* hSub = new QLabel(
        QString::fromStdString(arke::trReplace(lang, "app.themeStudio.subtitle", "count",
                                               std::to_string(store_.allThemes().size()))),
        this);
    hSub->setObjectName("MutedLabel");
    titleCol->addWidget(hTitle);
    titleCol->addWidget(hSub);
    hdr->addLayout(titleCol, 1);

    auto* newBtn = new QPushButton("+ " + QString::fromStdString(arke::tr(lang, "app.themeStudio.newTheme")), this);
    newBtn->setObjectName("PrimaryBtn");
    connect(newBtn, &QPushButton::clicked, this, &ThemeStudioDialog::createNewTheme);
    hdr->addWidget(newBtn);

    auto* closeBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "app.themeStudio.close")), this);
    connect(closeBtn, &QPushButton::clicked, this, [this]() {
      store_.setPreviewTheme(std::nullopt);
      if (onThemeChanged_) onThemeChanged_();
      accept();
    });
    hdr->addWidget(closeBtn);
    root->addLayout(hdr);

    auto* split = new QSplitter(Qt::Horizontal, this);

    auto* leftPane = new QWidget(split);
    auto* leftLayout = new QVBoxLayout(leftPane);
    leftLayout->setContentsMargins(0, 0, 8, 0);
    leftLayout->setSpacing(8);

    searchEdit_ = new QLineEdit(leftPane);
    searchEdit_->setPlaceholderText(QString::fromStdString(arke::tr(lang, "app.themeStudio.searchPlaceholder")));
    connect(searchEdit_, &QLineEdit::textChanged, this, &ThemeStudioDialog::rebuildList);
    leftLayout->addWidget(searchEdit_);

    auto* filterRow = new QHBoxLayout();
    filterRow->setSpacing(6);
    auto addFilter = [&](const QString& key, const std::string& labelKey) {
      auto* b = new QPushButton(QString::fromStdString(arke::tr(lang, labelKey)), leftPane);
      b->setObjectName(key == filter_ ? "PillActive" : "PillBtn");
      connect(b, &QPushButton::clicked, this, [this, key]() {
        filter_ = key;
        refreshFilterButtons();
        rebuildList();
      });
      filterBtns_[key] = b;
      filterRow->addWidget(b);
    };
    addFilter("all", "app.themeStudio.filters.all");
    addFilter("dark", "app.themeStudio.filters.dark");
    addFilter("light", "app.themeStudio.filters.light");
    addFilter("custom", "app.themeStudio.filters.custom");
    filterRow->addStretch();
    leftLayout->addLayout(filterRow);

    auto* scroll = new QScrollArea(leftPane);
    scroll->setWidgetResizable(true);
    listContainer_ = new QWidget();
    listLayout_ = new QVBoxLayout(listContainer_);
    listLayout_->setContentsMargins(2, 2, 6, 2);
    listLayout_->setSpacing(6);
    listLayout_->addStretch();
    scroll->setWidget(listContainer_);
    leftLayout->addWidget(scroll, 1);

    auto* rightPane = new QFrame(split);
    rightPane->setObjectName("Card");
    auto* rightLayout = new QVBoxLayout(rightPane);
    rightLayout->setContentsMargins(16, 16, 16, 16);
    rightLayout->setSpacing(12);

    previewBox_ = new QFrame(rightPane);
    previewBox_->setMinimumHeight(110);
    auto* pvLayout = new QVBoxLayout(previewBox_);
    pvLayout->setContentsMargins(14, 12, 14, 12);
    pvLayout->setSpacing(6);
    pvTitle_ = new QLabel("ARK-E · Preview", previewBox_);
    QFont pvf = pvTitle_->font(); pvf.setPointSize(13); pvf.setBold(true); pvTitle_->setFont(pvf);
    pvMuted_ = new QLabel("Personal memory archive · lightweight offline vault", previewBox_);
    pvMuted_->setWordWrap(true);
    auto* pvBadgeRow = new QHBoxLayout();
    pvAccentChip_ = new QLabel("ACTIVE ACCENT", previewBox_);
    pvAccentChip_->setContentsMargins(10, 4, 10, 4);
    pvBadgeRow->addWidget(pvAccentChip_, 0, Qt::AlignLeft);
    pvBadgeRow->addStretch();
    pvLayout->addWidget(pvTitle_);
    pvLayout->addWidget(pvMuted_);
    pvLayout->addLayout(pvBadgeRow);
    rightLayout->addWidget(previewBox_);

    auto* metaRow = new QHBoxLayout();
    auto* nameCol = new QVBoxLayout();
    auto* nameLbl = new QLabel(QString::fromStdString(arke::tr(lang, "app.themeStudio.themeName")), rightPane);
    nameLbl->setObjectName("MutedLabel");
    nameEdit_ = new QLineEdit(rightPane);
    connect(nameEdit_, &QLineEdit::textEdited, this, [this](const QString& txt) {
      draft_.name = txt.toStdString();
      updatePreviewWidget();
    });
    nameCol->addWidget(nameLbl);
    nameCol->addWidget(nameEdit_);
    metaRow->addLayout(nameCol, 1);

    auto* varCol = new QVBoxLayout();
    auto* varLbl = new QLabel(QString::fromStdString(arke::tr(lang, "app.themeStudio.variant")), rightPane);
    varLbl->setObjectName("MutedLabel");
    variantCombo_ = new QComboBox(rightPane);
    variantCombo_->addItem("dark");
    variantCombo_->addItem("light");
    connect(variantCombo_, &QComboBox::currentTextChanged, this, [this](const QString& v) {
      draft_.variant = v.toStdString();
      updatePreviewWidget();
    });
    varCol->addWidget(varLbl);
    varCol->addWidget(variantCombo_);
    metaRow->addLayout(varCol);
    rightLayout->addLayout(metaRow);

    auto* tokensGrid = new QGridLayout();
    tokensGrid->setSpacing(8);
    addTokenRow(tokensGrid, 0, "bg", arke::tr(lang, "app.themeStudio.tokens.bg"));
    addTokenRow(tokensGrid, 1, "bg2", arke::tr(lang, "app.themeStudio.tokens.bg2"));
    addTokenRow(tokensGrid, 2, "fg", arke::tr(lang, "app.themeStudio.tokens.fg"));
    addTokenRow(tokensGrid, 3, "fgMuted", arke::tr(lang, "app.themeStudio.tokens.fgMuted"));
    addTokenRow(tokensGrid, 4, "accent", arke::tr(lang, "app.themeStudio.tokens.accent"));
    addTokenRow(tokensGrid, 5, "line", arke::tr(lang, "app.themeStudio.tokens.line"));
    rightLayout->addLayout(tokensGrid);

    rightLayout->addStretch();

    auto* actionRow1 = new QHBoxLayout();
    actionRow1->setSpacing(8);
    auto* applyBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "app.themeStudio.apply")), rightPane);
    connect(applyBtn, &QPushButton::clicked, this, [this]() {
      store_.setPreviewTheme(draft_);
      if (onThemeChanged_) onThemeChanged_();
    });

    auto* saveBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "common.save")), rightPane);
    connect(saveBtn, &QPushButton::clicked, this, [this]() {
      draft_ = store_.saveThemeToCatalog(draft_);
      selectedId_ = draft_.id;
      rebuildList();
      syncInspectorFromDraft();
    });

    auto* applySaveBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "app.themeStudio.applyAndSave")), rightPane);
    applySaveBtn->setObjectName("PrimaryBtn");
    connect(applySaveBtn, &QPushButton::clicked, this, [this]() {
      store_.applyAndSaveTheme(draft_);
      draft_ = store_.savedTheme();
      selectedId_ = draft_.id;
      if (onThemeChanged_) onThemeChanged_();
      rebuildList();
      syncInspectorFromDraft();
    });
    actionRow1->addWidget(applyBtn);
    actionRow1->addWidget(saveBtn);
    actionRow1->addWidget(applySaveBtn, 1);
    rightLayout->addLayout(actionRow1);

    auto* actionRow2 = new QHBoxLayout();
    actionRow2->setSpacing(8);
    auto* dupBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "app.themeStudio.duplicate")), rightPane);
    connect(dupBtn, &QPushButton::clicked, this, [this]() {
      arke::ThemeConfig copy = draft_;
      copy.id = arke::generateUniqueId("custom");
      copy.name = draft_.name + " Copy";
      copy.family = "Custom";
      copy.isCustom = true;
      copy.isEdited = false;
      draft_ = store_.saveThemeToCatalog(copy);
      selectedId_ = draft_.id;
      rebuildList();
      syncInspectorFromDraft();
    });

    deleteResetBtn_ = new QPushButton(QString::fromStdString(arke::tr(lang, "common.delete")), rightPane);
    deleteResetBtn_->setObjectName("DangerBtn");
    connect(deleteResetBtn_, &QPushButton::clicked, this, [this]() {
      store_.deleteOrResetTheme(draft_.id);
      draft_ = store_.savedTheme();
      selectedId_ = draft_.id;
      if (onThemeChanged_) onThemeChanged_();
      rebuildList();
      syncInspectorFromDraft();
    });
    actionRow2->addWidget(dupBtn);
    actionRow2->addWidget(deleteResetBtn_);
    rightLayout->addLayout(actionRow2);

    split->addWidget(leftPane);
    split->addWidget(rightPane);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 2);
    root->addWidget(split, 1);

    rebuildList();
    syncInspectorFromDraft();
  }

  void reject() override {
    store_.setPreviewTheme(std::nullopt);
    if (onThemeChanged_) onThemeChanged_();
    QDialog::reject();
  }

private:
  struct TokenWidgets {
    QPushButton* swatch = nullptr;
    QLineEdit* hex = nullptr;
  };

  arke::VaultStore& store_;
  std::function<void()> onThemeChanged_;
  arke::ThemeConfig draft_;
  std::string selectedId_;
  QString filter_ = "all";

  QLineEdit* searchEdit_ = nullptr;
  std::unordered_map<QString, QPushButton*> filterBtns_;
  QWidget* listContainer_ = nullptr;
  QVBoxLayout* listLayout_ = nullptr;

  QFrame* previewBox_ = nullptr;
  QLabel* pvTitle_ = nullptr;
  QLabel* pvMuted_ = nullptr;
  QLabel* pvAccentChip_ = nullptr;
  QLineEdit* nameEdit_ = nullptr;
  QComboBox* variantCombo_ = nullptr;
  QPushButton* deleteResetBtn_ = nullptr;
  std::unordered_map<std::string, TokenWidgets> tokenWidgets_;

  void refreshFilterButtons() {
    for (auto& [k, b] : filterBtns_) {
      b->setObjectName(k == filter_ ? "PillActive" : "PillBtn");
      b->style()->unpolish(b);
      b->style()->polish(b);
    }
  }

  std::string& tokenRef(const std::string& key) {
    if (key == "bg") return draft_.bg;
    if (key == "bg2") return draft_.bg2;
    if (key == "fg") return draft_.fg;
    if (key == "fgMuted") return draft_.fgMuted;
    if (key == "accent") return draft_.accent;
    return draft_.line;
  }

  void addTokenRow(QGridLayout* grid, int row, const std::string& key, const std::string& label) {
    auto* lbl = new QLabel(QString::fromStdString(label), this);
    auto* swatch = new QPushButton(this);
    swatch->setFixedSize(36, 26);
    auto* hex = new QLineEdit(this);
    hex->setMaxLength(7);

    connect(swatch, &QPushButton::clicked, this, [this, key, hex]() {
      QColor picked = QColorDialog::getColor(qcolor(tokenRef(key)), this, "Pick Color");
      if (picked.isValid()) {
        std::string h = picked.name(QColor::HexRgb).toLower().toStdString();
        tokenRef(key) = h;
        hex->setText(QString::fromStdString(h));
        updatePreviewWidget();
      }
    });

    connect(hex, &QLineEdit::textEdited, this, [this, key](const QString& txt) {
      std::string s = txt.toStdString();
      if (arke::isValidHex(s)) {
        tokenRef(key) = arke::normalizeHex(s, tokenRef(key));
        updatePreviewWidget();
      }
    });

    tokenWidgets_[key] = {swatch, hex};
    grid->addWidget(lbl, row, 0);
    grid->addWidget(swatch, row, 1);
    grid->addWidget(hex, row, 2);
  }

  void createNewTheme() {
    arke::ThemeConfig t = store_.activeTheme();
    t.id = arke::generateUniqueId("custom");
    t.name = "My Theme";
    t.family = "Custom";
    t.isCustom = true;
    t.isEdited = false;
    draft_ = store_.saveThemeToCatalog(t);
    selectedId_ = draft_.id;
    rebuildList();
    syncInspectorFromDraft();
  }

  void syncInspectorFromDraft() {
    nameEdit_->setText(QString::fromStdString(draft_.name));
    variantCombo_->setCurrentText(QString::fromStdString(draft_.variant));
    for (const char* key : {"bg", "bg2", "fg", "fgMuted", "accent", "line"}) {
      std::string val = tokenRef(key);
      tokenWidgets_[key].hex->setText(QString::fromStdString(val));
    }
    const std::string lang = store_.language();
    if (draft_.isCustom) {
      deleteResetBtn_->setText(QString::fromStdString(arke::tr(lang, "common.delete")));
      deleteResetBtn_->setEnabled(true);
    } else {
      deleteResetBtn_->setText(QString::fromStdString(arke::tr(lang, "app.themeStudio.resetDefault")));
      deleteResetBtn_->setEnabled(draft_.isEdited);
    }
    updatePreviewWidget();
  }

  void updatePreviewWidget() {
    for (const char* key : {"bg", "bg2", "fg", "fgMuted", "accent", "line"}) {
      QString val = QString::fromStdString(tokenRef(key));
      tokenWidgets_[key].swatch->setStyleSheet(
          QString("background-color: %1; border: 1px solid %2; border-radius: 5px;")
              .arg(val, QString::fromStdString(draft_.line)));
    }
    QString onAccent = QString::fromStdString(arke::contrastOnAccent(draft_.accent));
    previewBox_->setStyleSheet(
        QString("background-color: %1; border: 1px solid %2; border-radius: 10px;")
            .arg(QString::fromStdString(draft_.bg), QString::fromStdString(draft_.line)));
    pvTitle_->setStyleSheet(QString("color: %1; background: transparent;").arg(QString::fromStdString(draft_.fg)));
    pvTitle_->setText(QString::fromStdString(draft_.name + " · " + draft_.variant));
    pvMuted_->setStyleSheet(QString("color: %1; background: transparent;").arg(QString::fromStdString(draft_.fgMuted)));
    pvAccentChip_->setStyleSheet(
        QString("background-color: %1; color: %2; border-radius: 6px; padding: 4px 10px; font-weight: bold;")
            .arg(QString::fromStdString(draft_.accent), onAccent));
  }

  void rebuildList() {
    while (listLayout_->count() > 1) {
      QLayoutItem* item = listLayout_->takeAt(0);
      if (item->widget()) item->widget()->deleteLater();
      delete item;
    }

    QString q = searchEdit_->text().trimmed().toLower();
    const std::string savedId = store_.savedTheme().id;
    const std::string lang = store_.language();

    for (const auto& t : store_.allThemes()) {
      if (filter_ == "dark" && t.variant != "dark") continue;
      if (filter_ == "light" && t.variant != "light") continue;
      if (filter_ == "custom" && !t.isCustom && !t.isEdited) continue;

      QString qName = QString::fromStdString(t.name);
      QString qFamily = QString::fromStdString(t.family);
      if (!q.isEmpty() && !qName.toLower().contains(q) && !qFamily.toLower().contains(q)) continue;

      auto* rowFrame = new QFrame(listContainer_);
      bool isSelected = (t.id == selectedId_);
      QString borderColor = isSelected ? QString::fromStdString(draft_.accent) : QString::fromStdString(store_.activeTheme().line);
      rowFrame->setStyleSheet(
          QString("QFrame { background-color: %1; border: 1px solid %2; border-radius: 8px; }")
              .arg(QString::fromStdString(t.bg2), borderColor));

      auto* rowL = new QHBoxLayout(rowFrame);
      rowL->setContentsMargins(10, 8, 10, 8);
      rowL->setSpacing(10);

      auto* strip = new QHBoxLayout();
      strip->setSpacing(3);
      for (const std::string& hex : {t.bg, t.bg2, t.fg, t.accent, t.line}) {
        auto* dot = new QLabel(rowFrame);
        dot->setFixedSize(12, 18);
        dot->setStyleSheet(QString("background-color: %1; border-radius: 3px; border: 1px solid #00000033;")
                               .arg(QString::fromStdString(hex)));
        strip->addWidget(dot);
      }
      rowL->addLayout(strip);

      auto* infoL = new QVBoxLayout();
      infoL->setSpacing(2);
      auto* nameL = new QLabel(qName, rowFrame);
      nameL->setStyleSheet(QString("color: %1; font-weight: bold; background: transparent; border: none;")
                               .arg(QString::fromStdString(t.fg)));
      QString subStr = qFamily + " · " + QString::fromStdString(t.variant);
      if (t.id == savedId) subStr += " · " + QString::fromStdString(arke::tr(lang, "app.themeStudio.active"));
      if (t.isEdited) subStr += " · " + QString::fromStdString(arke::tr(lang, "app.themeStudio.edited"));
      if (t.isCustom) subStr += " · " + QString::fromStdString(arke::tr(lang, "app.themeStudio.custom"));
      auto* subL = new QLabel(subStr, rowFrame);
      subL->setStyleSheet(QString("color: %1; font-size: 11px; background: transparent; border: none;")
                              .arg(QString::fromStdString(t.fgMuted)));
      infoL->addWidget(nameL);
      infoL->addWidget(subL);
      rowL->addLayout(infoL, 1);

      auto* pickBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "app.themeStudio.apply")), rowFrame);
      connect(pickBtn, &QPushButton::clicked, this, [this, t]() {
        draft_ = t;
        selectedId_ = t.id;
        store_.setPreviewTheme(draft_);
        if (onThemeChanged_) onThemeChanged_();
        syncInspectorFromDraft();
        rebuildList();
      });
      rowL->addWidget(pickBtn);

      listLayout_->insertWidget(listLayout_->count() - 1, rowFrame);
    }
  }
};

} // namespace arke_qt
