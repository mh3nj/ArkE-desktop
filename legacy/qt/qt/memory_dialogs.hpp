#pragma once

#include <QColorDialog>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QTextEdit>
#include <QUrl>
#include <QVBoxLayout>
#include <functional>

#include "../../../src/core/i18n_data.hpp"
#include "../../../src/core/vault_store.hpp"
#include "gift_dialog.hpp"
#include "theme_qss.hpp"

namespace arke_qt {

class AddEditMemoryDialog : public QDialog {
  Q_OBJECT
public:
  AddEditMemoryDialog(arke::VaultStore& store,
                      std::optional<arke::Memory> existing,
                      QWidget* parent = nullptr)
      : QDialog(parent), store_(store), existing_(std::move(existing)) {
    const std::string lang = store_.language();
    setWindowTitle(QString::fromStdString(arke::tr(lang, existing_ ? "chaos.editMemory" : "addMemory.title")));
    setMinimumWidth(520);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 20, 20, 20);
    root->setSpacing(12);

    photoPreview_ = new QLabel(this);
    photoPreview_->setAlignment(Qt::AlignCenter);
    photoPreview_->setMinimumHeight(170);
    photoPreview_->setStyleSheet(QString("border: 1px dashed %1; border-radius: 8px;")
                                     .arg(QString::fromStdString(store_.activeTheme().line)));
    if (existing_) {
      QPixmap pm(QString::fromStdString(store_.resolveMediaPath(existing_->photoPath).string()));
      if (!pm.isNull()) photoPreview_->setPixmap(pm.scaled(460, 170, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    } else {
      photoPreview_->setText(QString::fromStdString(arke::tr(lang, "addMemoryModal.tapToChoose")));
    }
    root->addWidget(photoPreview_);

    auto* pickPhotoBtn = new QPushButton(
        QString::fromStdString(arke::tr(lang, existing_ ? "chaos.changeImageGif" : "addMemory.clickToBrowse")), this);
    connect(pickPhotoBtn, &QPushButton::clicked, this, [this]() {
      QString p = QFileDialog::getOpenFileName(this, "Select Image", QString(), "Images (*.png *.jpg *.jpeg *.webp *.gif *.bmp)");
      if (p.isEmpty()) return;
      chosenPhoto_ = p.toStdString();
      QPixmap pm(p);
      if (!pm.isNull()) photoPreview_->setPixmap(pm.scaled(460, 170, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    });
    root->addWidget(pickPhotoBtn);

    auto* storyLbl = new QLabel(QString::fromStdString(arke::tr(lang, "addMemory.yourStory")), this);
    storyEdit_ = new QTextEdit(this);
    storyEdit_->setMaximumHeight(110);
    storyEdit_->setPlaceholderText(QString::fromStdString(arke::tr(lang, "addMemory.storyPlaceholder")));
    if (existing_) storyEdit_->setPlainText(QString::fromStdString(arke::storyToPlain(existing_->story)));
    root->addWidget(storyLbl);
    root->addWidget(storyEdit_);

    auto* moodRow = new QHBoxLayout();
    auto* moodLbl = new QLabel(QString::fromStdString(arke::tr(lang, "addMemoryModal.mood")), this);
    moodCombo_ = new QComboBox(this);
    populateMoods(existing_ ? existing_->mood : "quiet-joy");

    auto* newMoodBtn = new QPushButton("+ " + QString::fromStdString(arke::tr(lang, "memoryView.mood")), this);
    connect(newMoodBtn, &QPushButton::clicked, this, [this]() {
      customMoodPanel_->setVisible(!customMoodPanel_->isVisible());
    });
    moodRow->addWidget(moodLbl);
    moodRow->addWidget(moodCombo_, 1);
    moodRow->addWidget(newMoodBtn);
    root->addLayout(moodRow);

    customMoodPanel_ = new QFrame(this);
    customMoodPanel_->setObjectName("Card");
    customMoodPanel_->setVisible(false);
    auto* cmL = new QHBoxLayout(customMoodPanel_);
    cmL->setContentsMargins(10, 8, 10, 8);
    cmL->setSpacing(6);
    cmEmoji_ = new QLineEdit("😌", customMoodPanel_); cmEmoji_->setFixedWidth(44);
    cmLabel_ = new QLineEdit(customMoodPanel_); cmLabel_->setPlaceholderText("Mood name...");
    auto* cmColorBtn = new QPushButton("Color", customMoodPanel_);
    connect(cmColorBtn, &QPushButton::clicked, this, [this]() {
      QColor c = QColorDialog::getColor(qcolor(cmColorHex_), this, "Mood Color");
      if (c.isValid()) cmColorHex_ = c.name(QColor::HexRgb).toStdString();
    });
    auto* cmAddBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "chaos.add")), customMoodPanel_);
    connect(cmAddBtn, &QPushButton::clicked, this, [this]() {
      QString lbl = cmLabel_->text().trimmed();
      if (lbl.isEmpty()) return;
      auto md = store_.addCustomMood(lbl.toStdString(), cmEmoji_->text().trimmed().toStdString(), cmColorHex_);
      populateMoods(md.value);
      cmLabel_->clear();
      customMoodPanel_->setVisible(false);
    });
    cmL->addWidget(cmEmoji_);
    cmL->addWidget(cmLabel_, 1);
    cmL->addWidget(cmColorBtn);
    cmL->addWidget(cmAddBtn);
    root->addWidget(customMoodPanel_);

    auto* locLbl = new QLabel(QString::fromStdString(arke::tr(lang, "addMemory.locationLabel")), this);
    locEdit_ = new QLineEdit(this);
    locEdit_->setPlaceholderText(QString::fromStdString(arke::tr(lang, "addMemory.locationPlaceholder")));
    if (existing_ && existing_->location) locEdit_->setText(QString::fromStdString(existing_->location->name));
    root->addWidget(locLbl);
    root->addWidget(locEdit_);

    auto* btnRow = new QHBoxLayout();
    auto* cancelBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "common.cancel")), this);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    auto* saveBtn = new QPushButton(QString::fromStdString(arke::tr(lang, existing_ ? "chaos.saveChanges" : "addMemory.saveMemory")), this);
    saveBtn->setObjectName("PrimaryBtn");
    connect(saveBtn, &QPushButton::clicked, this, [this]() {
      QString story = storyEdit_->toPlainText().trimmed();
      if (!existing_ && chosenPhoto_.empty()) {
        QMessageBox::warning(this, "ARK-E", "Please select a photo for this memory.");
        return;
      }
      if (story.isEmpty()) {
        QMessageBox::warning(this, "ARK-E", "Please write a story.");
        return;
      }
      std::string moodVal = moodCombo_->currentData().toString().toStdString();
      std::string loc = locEdit_->text().trimmed().toStdString();
      if (existing_) {
        store_.updateMemory(existing_->id, story.toStdString(), moodVal, loc, chosenPhoto_);
      } else {
        store_.addMemoryFromFile(chosenPhoto_, story.toStdString(), moodVal, loc);
      }
      accept();
    });
    btnRow->addStretch();
    btnRow->addWidget(cancelBtn);
    btnRow->addWidget(saveBtn);
    root->addLayout(btnRow);
  }

private:
  arke::VaultStore& store_;
  std::optional<arke::Memory> existing_;
  arke::fs::path chosenPhoto_;
  QLabel* photoPreview_ = nullptr;
  QTextEdit* storyEdit_ = nullptr;
  QComboBox* moodCombo_ = nullptr;
  QLineEdit* locEdit_ = nullptr;
  QFrame* customMoodPanel_ = nullptr;
  QLineEdit* cmEmoji_ = nullptr;
  QLineEdit* cmLabel_ = nullptr;
  std::string cmColorHex_ = "#6bc577";

  void populateMoods(const std::string& selectValue) {
    moodCombo_->clear();
    int selIdx = 0;
    auto moods = store_.allMoods();
    for (size_t i = 0; i < moods.size(); ++i) {
      moodCombo_->addItem(QString::fromStdString(moods[i].emoji + " " + moods[i].label),
                          QString::fromStdString(moods[i].value));
      if (moods[i].value == selectValue) selIdx = static_cast<int>(i);
    }
    moodCombo_->setCurrentIndex(selIdx);
  }
};

class MemoryDetailDialog : public QDialog {
  Q_OBJECT
public:
  MemoryDetailDialog(arke::VaultStore& store,
                     const std::string& memoryId,
                     std::function<void()> onChanged,
                     QWidget* parent = nullptr)
      : QDialog(parent), store_(store), memoryId_(memoryId), onChanged_(std::move(onChanged)) {
    store_.incrementViewed(memoryId_);
    if (onChanged_) onChanged_();

    const std::string lang = store_.language();
    setWindowTitle(QString::fromStdString(arke::tr(lang, "common.memory_one")));
    resize(780, 680);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(18, 18, 18, 18);
    root->setSpacing(12);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    bodyWidget_ = new QWidget();
    bodyLayout_ = new QVBoxLayout(bodyWidget_);
    bodyLayout_->setContentsMargins(4, 4, 8, 4);
    bodyLayout_->setSpacing(12);
    scroll->setWidget(bodyWidget_);
    root->addWidget(scroll, 1);

    auto* compFrame = new QFrame(this);
    compFrame->setObjectName("Card");
    auto* cl = new QVBoxLayout(compFrame);
    cl->setContentsMargins(12, 10, 12, 10);
    cl->setSpacing(6);

    replyTargetLbl_ = new QLabel(QString::fromStdString(arke::tr(lang, "memory.replyToSelf")), compFrame);
    replyTargetLbl_->setObjectName("AccentLabel");
    cl->addWidget(replyTargetLbl_);

    replyText_ = new QTextEdit(compFrame);
    replyText_->setMaximumHeight(68);
    replyText_->setPlaceholderText(QString::fromStdString(arke::tr(lang, "memoryView.writeToYourself")));
    cl->addWidget(replyText_);

    auto* attachRow = new QHBoxLayout();
    replyLinkEdit_ = new QLineEdit(compFrame);
    replyLinkEdit_->setPlaceholderText(QString::fromStdString(arke::tr(lang, "memoryView.linkPlaceholder")));
    auto* attachImgBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "memoryView.photoButton")), compFrame);
    attachImgCountLbl_ = new QLabel("", compFrame);
    attachImgCountLbl_->setObjectName("MutedLabel");
    connect(attachImgBtn, &QPushButton::clicked, this, [this]() {
      QStringList files = QFileDialog::getOpenFileNames(this, "Attach Images", QString(), "Images (*.png *.jpg *.jpeg *.webp *.gif)");
      for (const auto& f : files) pendingImgs_.emplace_back(f.toStdString());
      attachImgCountLbl_->setText(pendingImgs_.empty() ? "" : QString("+%1").arg(pendingImgs_.size()));
    });

    auto* clearParentBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "common.cancel")), compFrame);
    connect(clearParentBtn, &QPushButton::clicked, this, [this, lang]() {
      replyParentId_.reset();
      replyTargetLbl_->setText(QString::fromStdString(arke::tr(lang, "memory.replyToSelf")));
    });

    auto* sendBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "memoryView.send")), compFrame);
    sendBtn->setObjectName("PrimaryBtn");
    connect(sendBtn, &QPushButton::clicked, this, &MemoryDetailDialog::submitReply);

    attachRow->addWidget(replyLinkEdit_, 1);
    attachRow->addWidget(attachImgBtn);
    attachRow->addWidget(attachImgCountLbl_);
    attachRow->addWidget(clearParentBtn);
    attachRow->addWidget(sendBtn);
    cl->addLayout(attachRow);
    root->addWidget(compFrame);

    rebuild();
  }

private:
  arke::VaultStore& store_;
  std::string memoryId_;
  std::function<void()> onChanged_;
  QWidget* bodyWidget_ = nullptr;
  QVBoxLayout* bodyLayout_ = nullptr;
  QLabel* replyTargetLbl_ = nullptr;
  QTextEdit* replyText_ = nullptr;
  QLineEdit* replyLinkEdit_ = nullptr;
  QLabel* attachImgCountLbl_ = nullptr;
  std::optional<std::string> replyParentId_;
  std::vector<arke::fs::path> pendingImgs_;

  void submitReply() {
    QString content = replyText_->toPlainText().trimmed();
    QString link = replyLinkEdit_->text().trimmed();
    if (content.isEmpty() && pendingImgs_.empty() && link.isEmpty()) return;
    std::vector<std::string> links;
    if (!link.isEmpty()) links.push_back(link.toStdString());
    store_.addReply(memoryId_, content.toStdString(), replyParentId_, pendingImgs_, links);
    replyText_->clear();
    replyLinkEdit_->clear();
    pendingImgs_.clear();
    attachImgCountLbl_->setText("");
    replyParentId_.reset();
    replyTargetLbl_->setText(QString::fromStdString(arke::tr(store_.language(), "memory.replyToSelf")));
    if (onChanged_) onChanged_();
    rebuild();
  }

  void renderReplyTree(const arke::Memory& mem, const std::optional<std::string>& parentId, int depth) {
    const std::string lang = store_.language();
    for (const auto& r : mem.replies) {
      if (r.parentReplyId != parentId) continue;

      auto* rf = new QFrame(bodyWidget_);
      rf->setObjectName("Card");
      auto* rl = new QVBoxLayout(rf);
      rl->setContentsMargins(12, 10, 12, 10);
      rl->setSpacing(6);

      auto* topRow = new QHBoxLayout();
      auto* dateLbl = new QLabel(QString::fromStdString(r.timestamp.substr(0, 10)), rf);
      dateLbl->setObjectName("MutedLabel");
      topRow->addWidget(dateLbl);
      topRow->addStretch();

      if (depth < 2) {
        auto* rBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "memoryView.reply")), rf);
        connect(rBtn, &QPushButton::clicked, this, [this, rid = r.id, depth, lang]() {
          replyParentId_ = rid;
          replyTargetLbl_->setText(
              QString::fromStdString(arke::trReplace(lang, "chaos.replyToPastSelf", "layer", std::to_string(depth + 2))));
          replyText_->setFocus();
        });
        topRow->addWidget(rBtn);
      }

      auto* delBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "memoryView.delete")), rf);
      delBtn->setObjectName("DangerBtn");
      connect(delBtn, &QPushButton::clicked, this, [this, rid = r.id]() {
        store_.deleteReply(memoryId_, rid);
        if (onChanged_) onChanged_();
        rebuild();
      });
      topRow->addWidget(delBtn);
      rl->addLayout(topRow);

      if (!r.content.empty()) {
        auto* txtLbl = new QLabel(QString::fromStdString(arke::storyToPlain(r.content)), rf);
        txtLbl->setWordWrap(true);
        rl->addWidget(txtLbl);
      }

      if (!r.imagePaths.empty()) {
        auto* imgRow = new QHBoxLayout();
        for (const auto& ip : r.imagePaths) {
          QPixmap pm(QString::fromStdString(store_.resolveMediaPath(ip).string()));
          if (!pm.isNull()) {
            auto* il = new QLabel(rf);
            il->setPixmap(pm.scaled(120, 90, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            imgRow->addWidget(il);
          }
        }
        imgRow->addStretch();
        rl->addLayout(imgRow);
      }

      for (const auto& lk : r.links) {
        auto* lb = new QPushButton("🔗 " + QString::fromStdString(lk.url), rf);
        connect(lb, &QPushButton::clicked, this, [url = QString::fromStdString(lk.url)]() {
          QDesktopServices::openUrl(QUrl(url));
        });
        rl->addWidget(lb, 0, Qt::AlignLeft);
      }

      auto* wrap = new QHBoxLayout();
      wrap->setContentsMargins(depth * 24, 0, 0, 0);
      wrap->addWidget(rf);
      bodyLayout_->addLayout(wrap);

      if (depth < 2) {
        renderReplyTree(mem, r.id, depth + 1);
      }
    }
  }

  void rebuild() {
    while (bodyLayout_->count() > 0) {
      QLayoutItem* item = bodyLayout_->takeAt(0);
      if (item->widget()) item->widget()->deleteLater();
      if (item->layout()) {
        while (item->layout()->count() > 0) {
          QLayoutItem* sub = item->layout()->takeAt(0);
          if (sub->widget()) sub->widget()->deleteLater();
          delete sub;
        }
      }
      delete item;
    }

    const arke::Memory* mem = store_.findMemory(memoryId_);
    if (!mem) {
      reject();
      return;
    }
    const std::string lang = store_.language();

    auto* actions = new QHBoxLayout();
    auto* editBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "common.edit")), bodyWidget_);
    connect(editBtn, &QPushButton::clicked, this, [this, m = *mem]() {
      AddEditMemoryDialog dlg(store_, m, this);
      if (dlg.exec() == QDialog::Accepted) {
        if (onChanged_) onChanged_();
        rebuild();
      }
    });

    auto* giftBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "common.gift")), bodyWidget_);
    connect(giftBtn, &QPushButton::clicked, this, [this, m = *mem]() {
      GiftDialog dlg(m, store_, this);
      dlg.exec();
    });

    auto* delBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "common.forget")), bodyWidget_);
    delBtn->setObjectName("DangerBtn");
    connect(delBtn, &QPushButton::clicked, this, [this, lang]() {
      auto ans = QMessageBox::question(this, QString::fromStdString(arke::tr(lang, "memory.deleteConfirm")),
                                       QString::fromStdString(arke::tr(lang, "memory.deleteConfirmMessage")));
      if (ans == QMessageBox::Yes) {
        store_.deleteMemory(memoryId_);
        if (onChanged_) onChanged_();
        accept();
      }
    });

    actions->addStretch();
    actions->addWidget(editBtn);
    actions->addWidget(giftBtn);
    actions->addWidget(delBtn);
    bodyLayout_->addLayout(actions);

    QPixmap pm(QString::fromStdString(store_.resolveMediaPath(mem->photoPath).string()));
    if (!pm.isNull()) {
      auto* imgLbl = new QLabel(bodyWidget_);
      imgLbl->setAlignment(Qt::AlignCenter);
      imgLbl->setPixmap(pm.scaled(680, 360, Qt::KeepAspectRatio, Qt::SmoothTransformation));
      bodyLayout_->addWidget(imgLbl);
    }

    std::string moodLabel = mem->mood;
    for (const auto& md : store_.allMoods()) {
      if (md.value == mem->mood) {
        moodLabel = md.emoji + " " + md.label;
        break;
      }
    }
    QString metaStr = QString::fromStdString(moodLabel + " · " + mem->dateAdded.substr(0, 10));
    if (mem->location) metaStr += " · 📍 " + QString::fromStdString(mem->location->name);
    metaStr += " · " + QString::fromStdString(arke::trReplace(lang, "chaos.viewsWithCount", "count",
                                                             std::to_string(mem->timesViewed)));
    auto* metaLbl = new QLabel(metaStr, bodyWidget_);
    metaLbl->setObjectName("MutedLabel");
    bodyLayout_->addWidget(metaLbl);

    auto* storyLbl = new QLabel(QString::fromStdString(arke::storyToPlain(mem->story)), bodyWidget_);
    storyLbl->setWordWrap(true);
    QFont sf = storyLbl->font(); sf.setPointSize(13); storyLbl->setFont(sf);
    bodyLayout_->addWidget(storyLbl);

    auto* repHdr = new QLabel(
        QString::fromStdString(arke::trReplace(lang, "chaos.repliesFromYou", "count", std::to_string(mem->replies.size()))),
        bodyWidget_);
    repHdr->setObjectName("MutedLabel");
    bodyLayout_->addWidget(repHdr);

    if (mem->replies.empty()) {
      auto* noRep = new QLabel(QString::fromStdString(arke::tr(lang, "memory.noReplies")), bodyWidget_);
      noRep->setObjectName("MutedLabel");
      bodyLayout_->addWidget(noRep);
    } else {
      renderReplyTree(*mem, std::nullopt, 0);
    }
    bodyLayout_->addStretch();
  }
};

} // namespace arke_qt
