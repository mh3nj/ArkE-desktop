#pragma once

#include <QComboBox>
#include <QDialog>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QTextEdit>
#include <QVBoxLayout>

#include "../../../src/core/i18n_data.hpp"
#include "../../../src/core/vault_store.hpp"
#include "theme_qss.hpp"

namespace arke_qt {

class GiftDialog : public QDialog {
  Q_OBJECT
public:
  GiftDialog(const arke::Memory& mem, const arke::VaultStore& store, QWidget* parent = nullptr)
      : QDialog(parent), mem_(mem), store_(store) {
    const std::string lang = store_.language();
    setWindowTitle(QString::fromStdString(arke::tr(lang, "gift.titleFull")));
    resize(780, 560);

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(16);

    auto* formCol = new QVBoxLayout();
    formCol->setSpacing(10);

    auto* rLbl = new QLabel(QString::fromStdString(arke::tr(lang, "gift.recipientLabel")), this);
    recipientEdit_ = new QLineEdit(this);
    recipientEdit_->setPlaceholderText(QString::fromStdString(arke::tr(lang, "gift.nameOrBlank")));
    connect(recipientEdit_, &QLineEdit::textChanged, this, &GiftDialog::renderCard);

    auto* mLbl = new QLabel(QString::fromStdString(arke::tr(lang, "gift.personalMessage")), this);
    msgEdit_ = new QTextEdit(this);
    msgEdit_->setMaximumHeight(90);
    msgEdit_->setPlainText(QString::fromStdString(arke::tr(lang, "gift.message")));
    connect(msgEdit_, &QTextEdit::textChanged, this, &GiftDialog::renderCard);

    auto* sLbl = new QLabel(QString::fromStdString(arke::tr(lang, "gift.backgroundStyle")), this);
    styleCombo_ = new QComboBox(this);
    styleCombo_->addItem("theme", "theme");
    styleCombo_->addItem("dark", "dark");
    styleCombo_->addItem("light", "light");
    connect(styleCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &GiftDialog::renderCard);

    auto* saveBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "gift.download")), this);
    saveBtn->setObjectName("PrimaryBtn");
    connect(saveBtn, &QPushButton::clicked, this, [this, lang]() {
      QString path = QFileDialog::getSaveFileName(this, "Save Gift Card", "arke-gift.png", "PNG Image (*.png)");
      if (path.isEmpty()) return;
      if (cardImg_.save(path, "PNG")) {
        QMessageBox::information(this, "ARK-E", QString::fromStdString(arke::tr(lang, "app.toasts.giftGenerated")));
      }
    });

    auto* closeBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "app.themeStudio.close")), this);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);

    formCol->addWidget(rLbl);
    formCol->addWidget(recipientEdit_);
    formCol->addWidget(mLbl);
    formCol->addWidget(msgEdit_);
    formCol->addWidget(sLbl);
    formCol->addWidget(styleCombo_);
    formCol->addStretch();
    formCol->addWidget(saveBtn);
    formCol->addWidget(closeBtn);

    previewLbl_ = new QLabel(this);
    previewLbl_->setAlignment(Qt::AlignCenter);
    previewLbl_->setMinimumSize(380, 480);

    root->addLayout(formCol, 1);
    root->addWidget(previewLbl_, 1);

    renderCard();
  }

private:
  arke::Memory mem_;
  const arke::VaultStore& store_;
  QLineEdit* recipientEdit_ = nullptr;
  QTextEdit* msgEdit_ = nullptr;
  QComboBox* styleCombo_ = nullptr;
  QLabel* previewLbl_ = nullptr;
  QImage cardImg_;

  void renderCard() {
    const auto theme = store_.activeTheme();
    const std::string lang = store_.language();
    QString style = styleCombo_->currentData().toString();

    QColor bg = qcolor(theme.bg);
    QColor bg2 = qcolor(theme.bg2);
    QColor fg = qcolor(theme.fg);
    QColor muted = qcolor(theme.fgMuted);
    QColor accent = qcolor(theme.accent);
    QColor line = qcolor(theme.line);

    if (style == "dark") {
      bg = QColor("#111014"); bg2 = QColor("#1b1920"); fg = QColor("#f4f2f7");
      muted = QColor("#9a95a6"); line = QColor("#2f2b38");
    } else if (style == "light") {
      bg = QColor("#f5f1ea"); bg2 = QColor("#eae3d8"); fg = QColor("#181512");
      muted = QColor("#6d655b"); line = QColor("#cfc5b7");
    }

    QImage img(960, 1200, QImage::Format_ARGB32);
    img.fill(bg);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    p.setPen(QPen(line, 2));
    p.setBrush(bg2);
    p.drawRoundedRect(36, 36, 888, 1128, 22, 22);

    p.setPen(accent);
    p.setFont(QFont("Monospace", 15, QFont::Bold));
    p.drawText(QRect(72, 68, 816, 40), Qt::AlignLeft | Qt::AlignVCenter,
               QString::fromStdString(arke::tr(lang, "gift.memoryGift")));

    QImage photo(QString::fromStdString(store_.resolveMediaPath(mem_.photoPath).string()));
    QRect photoRect(72, 128, 816, 520);
    p.setPen(QPen(line, 1.5));
    p.setBrush(bg);
    p.drawRoundedRect(photoRect, 14, 14);
    if (!photo.isNull()) {
      QImage scaled = photo.scaled(photoRect.size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
      QRect crop((scaled.width() - photoRect.width()) / 2, (scaled.height() - photoRect.height()) / 2,
                 photoRect.width(), photoRect.height());
      p.save();
      QPainterPath clip;
      clip.addRoundedRect(photoRect, 14, 14);
      p.setClipPath(clip);
      p.drawImage(photoRect, scaled, crop);
      p.restore();
    }

    p.setPen(fg);
    p.setFont(QFont("Monospace", 18));
    p.drawText(QRect(72, 676, 816, 170), Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop,
               QString::fromStdString(arke::storyToPlain(mem_.story)));

    QString recip = recipientEdit_->text().trimmed();
    QString msg = msgEdit_->toPlainText().trimmed();
    if (!recip.isEmpty()) {
      p.setPen(accent);
      p.setFont(QFont("Monospace", 14, QFont::Bold));
      p.drawText(QRect(72, 870, 816, 36), Qt::AlignLeft,
                 QString::fromStdString(arke::tr(lang, "gift.to")) + ": " + recip);
    }

    p.setPen(muted);
    p.setFont(QFont("Monospace", 13));
    p.drawText(QRect(72, 916, 816, 130), Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop, msg);

    p.setPen(muted);
    p.setFont(QFont("Monospace", 12));
    p.drawText(QRect(72, 1085, 816, 40), Qt::AlignLeft | Qt::AlignVCenter,
               QString::fromStdString(arke::tr(lang, "gift.footer")));

    cardImg_ = img;
    QPixmap pm = QPixmap::fromImage(img).scaled(previewLbl_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    previewLbl_->setPixmap(pm);
  }
};

} // namespace arke_qt
