#pragma once

#include <QApplication>
#include <QCloseEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QStackedWidget>
#include <QStyle>
#include <QSystemTrayIcon>
#include <QVBoxLayout>
#include <algorithm>
#include <random>

#include "../../../src/core/i18n_data.hpp"
#include "../../../src/core/vault_store.hpp"
#include "about_dialog.hpp"
#include "life_review_widget.hpp"
#include "memory_dialogs.hpp"
#include "settings_dialog.hpp"
#include "sky_widget.hpp"
#include "theme_qss.hpp"
#include "theme_studio_dialog.hpp"

namespace arke_qt {

class ClickableCard : public QFrame {
  Q_OBJECT
public:
  explicit ClickableCard(const std::string& memoryId, QWidget* parent = nullptr)
      : QFrame(parent), id_(memoryId) {
    setObjectName("MemoryCard");
    setCursor(Qt::PointingHandCursor);
  }
signals:
  void clicked(const QString& memoryId);
protected:
  void mousePressEvent(QMouseEvent*) override { emit clicked(QString::fromStdString(id_)); }
private:
  std::string id_;
};

class MainWindow : public QMainWindow {
  Q_OBJECT
public:
  explicit MainWindow(arke::VaultStore& store, QWidget* parent = nullptr)
      : QMainWindow(parent), store_(store) {
    setWindowTitle("ARK-E");
    setWindowIcon(QIcon(":/assets/logo_icon.png"));
    resize(1120, 740);

    auto* central = new QWidget(this);
    central->setObjectName("ArkeRoot");
    setCentralWidget(central);

    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Top bar
    headerBar_ = new QFrame(central);
    headerBar_->setObjectName("Card");
    auto* hl = new QHBoxLayout(headerBar_);
    hl->setContentsMargins(14, 10, 14, 10);
    hl->setSpacing(8);

    auto* brandBtn = new QPushButton("ARK-E", headerBar_);
    brandBtn->setIcon(QIcon(":/assets/logo_mark.png"));
    QFont bf = brandBtn->font(); bf.setBold(true); brandBtn->setFont(bf);
    connect(brandBtn, &QPushButton::clicked, this, [this]() {
      stack_->setCurrentIndex(0);
      lifeWidget_->setAnimating(true);
      updateNavButtons();
    });
    hl->addWidget(brandBtn);

    navConstBtn_ = new QPushButton(headerBar_);
    connect(navConstBtn_, &QPushButton::clicked, this, [this]() {
      stack_->setCurrentIndex(1);
      lifeWidget_->setAnimating(false);
      updateNavButtons();
    });
    hl->addWidget(navConstBtn_);

    viewToggleBtn_ = new QPushButton(headerBar_);
    connect(viewToggleBtn_, &QPushButton::clicked, this, [this]() {
      skyMode_ = !skyMode_;
      constStack_->setCurrentIndex(skyMode_ ? 1 : 0);
      stack_->setCurrentIndex(1);
      lifeWidget_->setAnimating(false);
      updateNavButtons();
    });
    hl->addWidget(viewToggleBtn_);

    shuffleBtn_ = new QPushButton(headerBar_);
    connect(shuffleBtn_, &QPushButton::clicked, this, &MainWindow::openRandomMemory);
    hl->addWidget(shuffleBtn_);

    hl->addStretch();

    addBtn_ = new QPushButton(headerBar_);
    addBtn_->setObjectName("PrimaryBtn");
    connect(addBtn_, &QPushButton::clicked, this, &MainWindow::openAddMemory);
    hl->addWidget(addBtn_);

    themeBtn_ = new QPushButton(headerBar_);
    connect(themeBtn_, &QPushButton::clicked, this, &MainWindow::openThemeStudio);
    hl->addWidget(themeBtn_);

    settingsBtn_ = new QPushButton(headerBar_);
    connect(settingsBtn_, &QPushButton::clicked, this, &MainWindow::openSettings);
    hl->addWidget(settingsBtn_);

    aboutBtn_ = new QPushButton(headerBar_);
    connect(aboutBtn_, &QPushButton::clicked, this, &MainWindow::openAbout);
    hl->addWidget(aboutBtn_);

    root->addWidget(headerBar_);

    // Stacked pages
    stack_ = new QStackedWidget(central);

    // Page 0: Landing with LifeReviewWidget + crisp overlay controls
    auto* landingPage = new QWidget(stack_);
    auto* lGrid = new QGridLayout(landingPage);
    lGrid->setContentsMargins(0, 0, 0, 0);
    lifeWidget_ = new LifeReviewWidget(landingPage);
    connect(lifeWidget_, &LifeReviewWidget::memoryClicked, this, [this](const QString& id) {
      openMemoryDetail(id.toStdString());
    });
    lGrid->addWidget(lifeWidget_, 0, 0);

    auto* overlay = new QWidget(landingPage);
    overlay->setAttribute(Qt::WA_TranslucentBackground);
    auto* ol = new QVBoxLayout(overlay);
    ol->setContentsMargins(24, 24, 24, 34);
    ol->addStretch();

    landingTitleLbl_ = new QLabel("ARKE", overlay);
    landingTitleLbl_->setAlignment(Qt::AlignCenter);
    QFont ltf = landingTitleLbl_->font(); ltf.setPointSize(24); ltf.setBold(true); landingTitleLbl_->setFont(ltf);
    landingHintLbl_ = new QLabel(overlay);
    landingHintLbl_->setObjectName("MutedLabel");
    landingHintLbl_->setAlignment(Qt::AlignCenter);

    auto* ctaRow = new QHBoxLayout();
    ctaRow->addStretch();
    enterBtn_ = new QPushButton(overlay);
    enterBtn_->setObjectName("PrimaryBtn");
    enterBtn_->setMinimumHeight(38);
    connect(enterBtn_, &QPushButton::clicked, this, [this]() {
      stack_->setCurrentIndex(1);
      lifeWidget_->setAnimating(false);
      updateNavButtons();
    });

    landingAddBtn_ = new QPushButton(overlay);
    landingAddBtn_->setMinimumHeight(38);
    connect(landingAddBtn_, &QPushButton::clicked, this, &MainWindow::openAddMemory);
    ctaRow->addWidget(enterBtn_);
    ctaRow->addSpacing(10);
    ctaRow->addWidget(landingAddBtn_);
    ctaRow->addStretch();

    ol->addWidget(landingTitleLbl_);
    ol->addWidget(landingHintLbl_);
    ol->addSpacing(12);
    ol->addLayout(ctaRow);
    lGrid->addWidget(overlay, 0, 0);
    stack_->addWidget(landingPage);

    // Page 1: Constellation (Filter/Search bar + Cards grid + 2D Sky)
    auto* constPage = new QWidget(stack_);
    auto* cLayout = new QVBoxLayout(constPage);
    cLayout->setContentsMargins(16, 12, 16, 16);
    cLayout->setSpacing(10);

    auto* filterBar = new QHBoxLayout();
    searchEdit_ = new QLineEdit(constPage);
    connect(searchEdit_, &QLineEdit::textChanged, this, &MainWindow::refreshMemoriesUI);
    filterBar->addWidget(searchEdit_, 1);

    moodFilterLayout_ = new QHBoxLayout();
    moodFilterLayout_->setSpacing(6);
    filterBar->addLayout(moodFilterLayout_);
    cLayout->addLayout(filterBar);

    constStack_ = new QStackedWidget(constPage);

    cardsScroll_ = new QScrollArea(constStack_);
    cardsScroll_->setWidgetResizable(true);
    cardsContainer_ = new QWidget();
    cardsGrid_ = new QGridLayout(cardsContainer_);
    cardsGrid_->setContentsMargins(2, 2, 6, 2);
    cardsGrid_->setSpacing(12);
    cardsScroll_->setWidget(cardsContainer_);
    constStack_->addWidget(cardsScroll_);

    skyWidget_ = new SkyWidget(constStack_);
    connect(skyWidget_, &SkyWidget::memoryClicked, this, [this](const QString& id) {
      openMemoryDetail(id.toStdString());
    });
    constStack_->addWidget(skyWidget_);

    cLayout->addWidget(constStack_, 1);
    stack_->addWidget(constPage);

    root->addWidget(stack_, 1);

    // Search shortcut (F)
    auto* searchSc = new QShortcut(QKeySequence(Qt::Key_F), this);
    connect(searchSc, &QShortcut::activated, this, [this]() {
      if (stack_->currentIndex() == 0) {
        stack_->setCurrentIndex(1);
        lifeWidget_->setAnimating(false);
        updateNavButtons();
      }
      searchEdit_->setFocus();
    });

    setupTrayIcon();
    applyThemeAndLanguage();
    refreshMemoriesUI();
  }

  void setForceQuit(bool fq) { forceQuit_ = fq; }

protected:
  void closeEvent(QCloseEvent* event) override {
    if (!forceQuit_ && store_.startupSettings().closeToTray && trayIcon_ && trayIcon_->isVisible()) {
      hide();
      event->ignore();
      return;
    }
    QMainWindow::closeEvent(event);
  }

  void resizeEvent(QResizeEvent* event) override {
    QMainWindow::resizeEvent(event);
    if (stack_->currentIndex() == 1 && !skyMode_) {
      rebuildCardsGrid(lastFiltered_);
    }
  }

private:
  arke::VaultStore& store_;
  QFrame* headerBar_ = nullptr;
  QPushButton* navConstBtn_ = nullptr;
  QPushButton* viewToggleBtn_ = nullptr;
  QPushButton* shuffleBtn_ = nullptr;
  QPushButton* addBtn_ = nullptr;
  QPushButton* themeBtn_ = nullptr;
  QPushButton* settingsBtn_ = nullptr;
  QPushButton* aboutBtn_ = nullptr;

  QStackedWidget* stack_ = nullptr;
  LifeReviewWidget* lifeWidget_ = nullptr;
  QLabel* landingTitleLbl_ = nullptr;
  QLabel* landingHintLbl_ = nullptr;
  QPushButton* enterBtn_ = nullptr;
  QPushButton* landingAddBtn_ = nullptr;

  QLineEdit* searchEdit_ = nullptr;
  QHBoxLayout* moodFilterLayout_ = nullptr;
  QStackedWidget* constStack_ = nullptr;
  QScrollArea* cardsScroll_ = nullptr;
  QWidget* cardsContainer_ = nullptr;
  QGridLayout* cardsGrid_ = nullptr;
  SkyWidget* skyWidget_ = nullptr;

  QSystemTrayIcon* trayIcon_ = nullptr;
  QAction* trayShowAct_ = nullptr;
  QAction* trayAddAct_ = nullptr;
  QAction* trayQuitAct_ = nullptr;

  bool skyMode_ = false;
  bool forceQuit_ = false;
  std::string activeMoodFilter_ = "all";
  std::vector<arke::Memory> lastFiltered_;

  void setupTrayIcon() {
    if (!QSystemTrayIcon::isSystemTrayAvailable()) return;
    trayIcon_ = new QSystemTrayIcon(QIcon(":/assets/logo_icon.png"), this);
    trayIcon_->setToolTip("ARK-E · Personal Memory Archive");

    auto* menu = new QMenu(this);
    trayShowAct_ = menu->addAction("Open ARK-E", this, [this]() {
      showNormal();
      raise();
      activateWindow();
    });
    trayAddAct_ = menu->addAction("+ Add Memory", this, [this]() {
      showNormal();
      raise();
      activateWindow();
      openAddMemory();
    });
    menu->addSeparator();
    trayQuitAct_ = menu->addAction("Quit", this, [this]() {
      forceQuit_ = true;
      qApp->quit();
    });
    trayIcon_->setContextMenu(menu);

    connect(trayIcon_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
      if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
        if (isVisible()) hide();
        else {
          showNormal();
          raise();
          activateWindow();
        }
      }
    });
    trayIcon_->show();
  }

  void updateNavButtons() {
    const std::string lang = store_.language();
    bool onConst = (stack_->currentIndex() == 1);
    navConstBtn_->setObjectName(onConst ? "PillActive" : "");
    navConstBtn_->style()->unpolish(navConstBtn_);
    navConstBtn_->style()->polish(navConstBtn_);
    viewToggleBtn_->setText(QString::fromStdString(skyMode_ ? arke::tr(lang, "mobile.memories") : arke::tr(lang, "common.map")));
  }

  void applyThemeAndLanguage() {
    const auto theme = store_.activeTheme();
    const std::string lang = store_.language();
    qApp->setLayoutDirection(arke::isRtlLanguage(lang) ? Qt::RightToLeft : Qt::LeftToRight);
    qApp->setStyleSheet(buildAppStylesheet(theme));

    lifeWidget_->setTheme(theme);
    skyWidget_->setTheme(theme);

    navConstBtn_->setText(QString::fromStdString(arke::tr(lang, "mobile.memories")));
    shuffleBtn_->setText(QString::fromStdString(arke::tr(lang, "common.shuffle")));
    addBtn_->setText("+ " + QString::fromStdString(arke::tr(lang, "common.addMemory")));
    themeBtn_->setText(QString::fromStdString(arke::tr(lang, "app.themeStudio.menuLabel")));
    settingsBtn_->setText(QString::fromStdString(arke::tr(lang, "atlas.options")));
    aboutBtn_->setText(QString::fromStdString(arke::tr(lang, "app.about.menuLabel")));

    landingTitleLbl_->setText(QString::fromStdString(arke::tr(lang, "landing.title")));
    enterBtn_->setText(QString::fromStdString(arke::tr(lang, "landing.button")));
    landingAddBtn_->setText("+ " + QString::fromStdString(arke::tr(lang, "common.addMemory")));
    searchEdit_->setPlaceholderText(QString::fromStdString(arke::tr(lang, "common.search")) + "...");

    if (trayAddAct_) trayAddAct_->setText("+ " + QString::fromStdString(arke::tr(lang, "common.addMemory")));

    updateNavButtons();
    refreshMemoriesUI();
  }

  void rebuildMoodFilters() {
    while (moodFilterLayout_->count() > 0) {
      QLayoutItem* it = moodFilterLayout_->takeAt(0);
      if (it->widget()) it->widget()->deleteLater();
      delete it;
    }
    const std::string lang = store_.language();
    auto addPill = [&](const std::string& val, const QString& label) {
      auto* b = new QPushButton(label, this);
      b->setObjectName(activeMoodFilter_ == val ? "PillActive" : "PillBtn");
      connect(b, &QPushButton::clicked, this, [this, val]() {
        activeMoodFilter_ = val;
        refreshMemoriesUI();
      });
      moodFilterLayout_->addWidget(b);
    };
    addPill("all", QString::fromStdString(arke::tr(lang, "constellation.all")));
    for (const auto& md : store_.allMoods()) {
      addPill(md.value, QString::fromStdString(md.emoji + " " + md.label));
    }
  }

  void refreshMemoriesUI() {
    const auto& all = store_.memories();
    const auto moods = store_.allMoods();
    const std::string lang = store_.language();

    lifeWidget_->setData(all, moods);
    skyWidget_->setData(all, moods);

    if (all.empty()) {
      landingHintLbl_->setText(QString::fromStdString(arke::tr(lang, "landing.noMemories")));
    } else {
      landingHintLbl_->setText(QString::fromStdString(
          std::to_string(all.size()) + " " +
          arke::tr(lang, all.size() == 1 ? "common.memory_one" : "common.memory_other") +
          " · " + arke::tr(lang, "landing.hint")));
    }

    rebuildMoodFilters();

    QString q = searchEdit_->text().trimmed().toLower();
    std::vector<arke::Memory> filtered;
    for (const auto& m : all) {
      if (activeMoodFilter_ != "all" && m.mood != activeMoodFilter_) continue;
      if (!q.isEmpty()) {
        QString story = QString::fromStdString(arke::storyToPlain(m.story)).toLower();
        QString loc = m.location ? QString::fromStdString(m.location->name).toLower() : "";
        if (!story.contains(q) && !loc.contains(q)) continue;
      }
      filtered.push_back(m);
    }
    lastFiltered_ = std::move(filtered);
    rebuildCardsGrid(lastFiltered_);
  }

  void rebuildCardsGrid(const std::vector<arke::Memory>& list) {
    while (cardsGrid_->count() > 0) {
      QLayoutItem* it = cardsGrid_->takeAt(0);
      if (it->widget()) it->widget()->deleteLater();
      delete it;
    }

    const std::string lang = store_.language();
    const auto moods = store_.allMoods();
    std::unordered_map<std::string, arke::MoodDefinition> moodMap;
    for (const auto& md : moods) moodMap[md.value] = md;

    if (list.empty()) {
      auto* emptyLbl = new QLabel(
          QString::fromStdString(store_.memories().empty() ? arke::tr(lang, "mobile.noMemories")
                                                           : arke::tr(lang, "common.noMatches")),
          cardsContainer_);
      emptyLbl->setObjectName("MutedLabel");
      emptyLbl->setAlignment(Qt::AlignCenter);
      cardsGrid_->addWidget(emptyLbl, 0, 0);
      return;
    }

    int cols = std::max(1, (cardsScroll_->viewport()->width() - 24) / 280);
    for (size_t i = 0; i < list.size(); ++i) {
      const auto& m = list[i];
      auto* card = new ClickableCard(m.id, cardsContainer_);
      connect(card, &ClickableCard::clicked, this, [this](const QString& id) {
        openMemoryDetail(id.toStdString());
      });

      auto* cl = new QVBoxLayout(card);
      cl->setContentsMargins(10, 10, 10, 10);
      cl->setSpacing(8);

      auto* imgLbl = new QLabel(card);
      imgLbl->setAlignment(Qt::AlignCenter);
      imgLbl->setFixedHeight(160);
      QPixmap pm(QString::fromStdString(store_.resolveMediaPath(m.thumbnailPath).string()));
      if (!pm.isNull()) {
        imgLbl->setPixmap(pm.scaled(260, 160, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
      } else {
        imgLbl->setText("ARK-E");
      }
      cl->addWidget(imgLbl);

      QString snippet = QString::fromStdString(arke::storyToPlain(m.story)).simplified();
      if (snippet.length() > 92) snippet = snippet.left(92) + "...";
      auto* stLbl = new QLabel(snippet, card);
      stLbl->setWordWrap(true);
      cl->addWidget(stLbl);

      std::string moodBadge = m.mood;
      if (auto mit = moodMap.find(m.mood); mit != moodMap.end()) {
        moodBadge = mit->second.emoji + " " + mit->second.label;
      }
      QString meta = QString::fromStdString(moodBadge + " · " + m.dateAdded.substr(0, 10));
      if (!m.replies.empty()) meta += QString(" · 💬 %1").arg(m.replies.size());
      auto* metaLbl = new QLabel(meta, card);
      metaLbl->setObjectName("MutedLabel");
      cl->addWidget(metaLbl);

      cardsGrid_->addWidget(card, static_cast<int>(i) / cols, static_cast<int>(i) % cols);
    }
  }

  void openAddMemory() {
    AddEditMemoryDialog dlg(store_, std::nullopt, this);
    if (dlg.exec() == QDialog::Accepted) {
      refreshMemoriesUI();
    }
  }

  void openMemoryDetail(const std::string& id) {
    MemoryDetailDialog dlg(store_, id, [this]() { refreshMemoriesUI(); }, this);
    dlg.exec();
    refreshMemoriesUI();
  }

  void openRandomMemory() {
    const auto& all = store_.memories();
    if (all.empty()) return;
    static std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<size_t> dist(0, all.size() - 1);
    openMemoryDetail(all[dist(rng)].id);
  }

  void openThemeStudio() {
    ThemeStudioDialog dlg(store_, [this]() { applyThemeAndLanguage(); }, this);
    dlg.exec();
    applyThemeAndLanguage();
  }

  void openSettings() {
    SettingsDialog dlg(
        store_,
        [this]() { applyThemeAndLanguage(); },
        [this]() { refreshMemoriesUI(); },
        this);
    dlg.exec();
    applyThemeAndLanguage();
  }

  void openAbout() {
    AboutDialog dlg(store_.language(), this);
    dlg.exec();
  }
};

} // namespace arke_qt
