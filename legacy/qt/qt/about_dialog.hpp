#pragma once

#include <QDesktopServices>
#include <QDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

#include "../../../src/core/i18n_data.hpp"

namespace arke_qt {

class AboutDialog : public QDialog {
  Q_OBJECT
public:
  AboutDialog(const std::string& lang, QWidget* parent = nullptr) : QDialog(parent) {
    setWindowTitle(QString::fromStdString(arke::tr(lang, "app.about.title")));
    setMinimumWidth(460);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 24, 24, 24);
    root->setSpacing(14);

    auto* logoLbl = new QLabel(this);
    logoLbl->setAlignment(Qt::AlignCenter);
    QPixmap pm(":/assets/logo_mark.png");
    if (!pm.isNull()) {
      logoLbl->setPixmap(pm.scaled(78, 78, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    root->addWidget(logoLbl);

    auto* titleLbl = new QLabel("ARK-E", this);
    titleLbl->setAlignment(Qt::AlignCenter);
    QFont tf = titleLbl->font();
    tf.setPointSize(16);
    tf.setBold(true);
    titleLbl->setFont(tf);
    root->addWidget(titleLbl);

    auto* tagLbl = new QLabel(QString::fromStdString(arke::tr(lang, "app.tagline")), this);
    tagLbl->setObjectName("MutedLabel");
    tagLbl->setAlignment(Qt::AlignCenter);
    root->addWidget(tagLbl);

    auto* card = new QFrame(this);
    card->setObjectName("Card");
    auto* cl = new QVBoxLayout(card);
    cl->setContentsMargins(16, 16, 16, 16);
    cl->setSpacing(10);

    auto* attrLbl = new QLabel(
        "designed by Mohsen Jafari(mh3n.com) from Dahgan(Dahgan.com). with the help of Parsegan(parsegan.com) brand identity designs.",
        card);
    attrLbl->setWordWrap(true);
    attrLbl->setAlignment(Qt::AlignCenter);
    cl->addWidget(attrLbl);

    auto* linksRow = new QHBoxLayout();
    linksRow->setSpacing(8);
    auto addLink = [&](const QString& label, const QString& url) {
      auto* btn = new QPushButton(label, card);
      connect(btn, &QPushButton::clicked, this, [url]() { QDesktopServices::openUrl(QUrl(url)); });
      linksRow->addWidget(btn);
    };
    addLink("mh3n.com", "https://mh3n.com");
    addLink("Dahgan.com", "https://dahgan.com");
    addLink("parsegan.com", "https://parsegan.com");
    addLink("mh3nj", "https://github.com/mh3nj");
    cl->addLayout(linksRow);

    root->addWidget(card);

    auto* closeBtn = new QPushButton(QString::fromStdString(arke::tr(lang, "app.themeStudio.close")), this);
    closeBtn->setObjectName("PrimaryBtn");
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    root->addWidget(closeBtn, 0, Qt::AlignRight);
  }
};

} // namespace arke_qt
