#pragma once

#include <QColor>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QTimer>
#include <QToolTip>
#include <QWidget>
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>

#include "../../../src/core/types.hpp"
#include "theme_qss.hpp"

namespace arke_qt {

class LifeReviewWidget : public QWidget {
  Q_OBJECT
public:
  explicit LifeReviewWidget(QWidget* parent = nullptr) : QWidget(parent) {
    setMouseTracking(true);
    logo_.load(":/assets/logo_mark.png");
    timer_.setInterval(33);
    connect(&timer_, &QTimer::timeout, this, [this]() {
      phase_ += 0.014;
      if (phase_ > 628.3185) phase_ -= 628.3185;
      update();
    });
    timer_.start();
  }

  void setTheme(const arke::ThemeConfig& theme) {
    theme_ = theme;
    update();
  }

  void setData(const std::vector<arke::Memory>& memories, const std::vector<arke::MoodDefinition>& moods) {
    memories_ = memories;
    moodColors_.clear();
    for (const auto& md : moods) moodColors_[md.value] = qcolor(md.color, qcolor(theme_.accent));
    update();
  }

  void setAnimating(bool active) {
    if (active && !timer_.isActive()) timer_.start();
    else if (!active && timer_.isActive()) timer_.stop();
  }

signals:
  void memoryClicked(const QString& memoryId);

protected:
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const double w = width();
    const double h = height();
    const double cx = w * 0.5;
    const double cy = h * 0.44;
    const double baseR = std::min(w, h) * 0.30;

    QColor bg = qcolor(theme_.bg);
    QColor bg2 = qcolor(theme_.bg2);
    QColor fg = qcolor(theme_.fg);
    QColor muted = qcolor(theme_.fgMuted);
    QColor accent = qcolor(theme_.accent);
    QColor line = qcolor(theme_.line);

    p.fillRect(rect(), bg);

    QRadialGradient glow(cx, cy, baseR * 1.45);
    QColor g0 = accent; g0.setAlpha(46);
    QColor g1 = bg2; g1.setAlpha(28);
    QColor g2 = bg; g2.setAlpha(0);
    glow.setColorAt(0.0, g0);
    glow.setColorAt(0.55, g1);
    glow.setColorAt(1.0, g2);
    p.fillRect(rect(), glow);

    for (int i = 0; i < 42; ++i) {
      double angle = i * 2.39996 + phase_ * (0.04 + (i % 5) * 0.012);
      double r = baseR * (0.28 + ((i * 37) % 100) / 88.0);
      double x = cx + std::cos(angle) * r;
      double y = cy + std::sin(angle) * r * 0.82;
      double alpha = 0.16 + 0.16 * std::sin(phase_ * 1.5 + i);
      QColor c = (i % 3 == 0) ? accent : muted;
      c.setAlphaF(std::clamp(alpha, 0.05, 0.42));
      p.setPen(Qt::NoPen);
      p.setBrush(c);
      double sz = 1.6 + (i % 3) * 0.7;
      p.drawEllipse(QPointF(x, y), sz, sz);
    }

    for (int ring = 1; ring <= 3; ++ring) {
      QColor rc = line;
      rc.setAlpha(155 - ring * 25);
      p.setPen(QPen(rc, 1.0, Qt::DashLine));
      p.setBrush(Qt::NoBrush);
      double rr = baseR * (0.48 + ring * 0.24) + std::sin(phase_ * 1.2 + ring) * 3.0;
      p.drawEllipse(QPointF(cx, cy), rr, rr * 0.86);
    }

    nodeHits_.clear();
    const size_t count = memories_.size();
    std::vector<QPointF> pts;
    pts.reserve(count);
    for (size_t i = 0; i < count; ++i) {
      double norm = static_cast<double>(i) / std::max<size_t>(1, count);
      double ringR = baseR * (0.52 + (i % 3) * 0.22);
      double speed = (i % 2 == 0 ? 1.0 : -0.7) * 0.18;
      double angle = norm * 6.283185 + phase_ * speed;
      double x = cx + std::cos(angle) * ringR;
      double y = cy + std::sin(angle) * ringR * 0.86;
      pts.emplace_back(x, y);
    }

    QColor arcColor = fg;
    arcColor.setAlpha(28);
    p.setPen(QPen(arcColor, 1.0));
    for (size_t i = 0; i < count; ++i) {
      for (size_t j = i + 1; j < count && j < i + 6; ++j) {
        if (memories_[i].mood == memories_[j].mood) {
          p.drawLine(pts[i], pts[j]);
        }
      }
    }

    for (size_t i = 0; i < count; ++i) {
      QColor mc = moodColors_.count(memories_[i].mood) ? moodColors_[memories_[i].mood] : accent;
      QColor halo = mc;
      halo.setAlpha(68);
      p.setPen(Qt::NoPen);
      p.setBrush(halo);
      p.drawEllipse(pts[i], 10.0, 10.0);

      p.setBrush(mc);
      p.setPen(QPen(fg, 1.0));
      p.drawEllipse(pts[i], 4.8, 4.8);
      nodeHits_.push_back({pts[i], memories_[i].id, memories_[i].story});
    }

    double pulse = 1.0 + 0.04 * std::sin(phase_ * 2.0);
    QColor coreBorder = accent;
    coreBorder.setAlpha(120);
    p.setPen(QPen(coreBorder, 1.4));
    p.setBrush(bg2);
    double centerR = 40.0 * pulse;
    p.drawEllipse(QPointF(cx, cy), centerR, centerR);

    if (!logo_.isNull()) {
      QPixmap scaled = logo_.scaled(46, 46, Qt::KeepAspectRatio, Qt::SmoothTransformation);
      p.drawPixmap(QPointF(cx - scaled.width() * 0.5, cy - scaled.height() * 0.5), scaled);
    }
  }

  void mouseMoveEvent(QMouseEvent* ev) override {
    for (const auto& nh : nodeHits_) {
      double dx = ev->position().x() - nh.pt.x();
      double dy = ev->position().y() - nh.pt.y();
      if (dx * dx + dy * dy <= 144.0) {
        setCursor(Qt::PointingHandCursor);
        QString plain = QString::fromStdString(arke::storyToPlain(nh.story)).left(72);
        QToolTip::showText(ev->globalPosition().toPoint(), plain, this);
        return;
      }
    }
    setCursor(Qt::ArrowCursor);
  }

  void mousePressEvent(QMouseEvent* ev) override {
    for (const auto& nh : nodeHits_) {
      double dx = ev->position().x() - nh.pt.x();
      double dy = ev->position().y() - nh.pt.y();
      if (dx * dx + dy * dy <= 144.0) {
        emit memoryClicked(QString::fromStdString(nh.id));
        return;
      }
    }
  }

private:
  struct NodeHit {
    QPointF pt;
    std::string id;
    std::string story;
  };
  QTimer timer_;
  double phase_ = 0.0;
  arke::ThemeConfig theme_;
  std::vector<arke::Memory> memories_;
  std::unordered_map<std::string, QColor> moodColors_;
  std::vector<NodeHit> nodeHits_;
  QPixmap logo_;
};

} // namespace arke_qt
