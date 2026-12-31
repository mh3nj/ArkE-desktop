#pragma once

#include <QColor>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>
#include <QWidget>
#include <cmath>
#include <unordered_map>
#include <vector>

#include "../../../src/core/types.hpp"
#include "theme_qss.hpp"

namespace arke_qt {

class SkyWidget : public QWidget {
  Q_OBJECT
public:
  explicit SkyWidget(QWidget* parent = nullptr) : QWidget(parent) {
    setMouseTracking(true);
    setMinimumHeight(420);
  }

  void setTheme(const arke::ThemeConfig& theme) {
    theme_ = theme;
    update();
  }

  void setData(const std::vector<arke::Memory>& memories, const std::vector<arke::MoodDefinition>& moods) {
    memories_ = memories;
    moodMap_.clear();
    for (const auto& m : moods) moodMap_[m.value] = m;
    update();
  }

signals:
  void memoryClicked(const QString& memoryId);

protected:
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    QColor bg = qcolor(theme_.bg);
    QColor fg = qcolor(theme_.fg);
    QColor muted = qcolor(theme_.fgMuted);
    QColor accent = qcolor(theme_.accent);
    QColor line = qcolor(theme_.line);

    p.fillRect(rect(), bg);

    const double w = width();
    const double h = height();
    const double cx = w * 0.5;
    const double cy = h * 0.5;

    for (int i = 0; i < 65; ++i) {
      double fx = std::fmod((i * 137.508), 100.0) / 100.0;
      double fy = std::fmod((i * 73.13 + 17.0), 100.0) / 100.0;
      QColor sc = muted;
      sc.setAlpha(55 + (i % 4) * 20);
      p.setPen(Qt::NoPen);
      p.setBrush(sc);
      p.drawEllipse(QPointF(fx * w, fy * h), 1.3, 1.3);
    }

    QColor ringC = line;
    ringC.setAlpha(150);
    p.setPen(QPen(ringC, 1.0, Qt::DotLine));
    p.setBrush(Qt::NoBrush);
    double maxR = std::min(w, h) * 0.42;
    for (int k = 1; k <= 3; ++k) {
      double rr = maxR * (k / 3.0);
      p.drawEllipse(QPointF(cx, cy), rr, rr * 0.85);
    }

    hits_.clear();
    const size_t n = memories_.size();
    if (n == 0) return;

    std::vector<QPointF> pts;
    pts.reserve(n);
    for (size_t i = 0; i < n; ++i) {
      double angle = i * 2.39996;
      double radius = maxR * std::sqrt((i + 0.6) / std::max<size_t>(1, n));
      pts.emplace_back(cx + std::cos(angle) * radius, cy + std::sin(angle) * radius * 0.85);
    }

    QColor conn = accent;
    conn.setAlpha(55);
    p.setPen(QPen(conn, 1.0));
    for (size_t i = 0; i < n; ++i) {
      for (size_t j = i + 1; j < n; ++j) {
        if (memories_[i].mood == memories_[j].mood) {
          p.drawLine(pts[i], pts[j]);
        }
      }
    }

    QFont f = p.font();
    f.setPointSize(9);
    p.setFont(f);

    for (size_t i = 0; i < n; ++i) {
      const auto& mem = memories_[i];
      QColor mc = accent;
      if (auto it = moodMap_.find(mem.mood); it != moodMap_.end()) {
        mc = qcolor(it->second.color, accent);
      }
      QColor glow = mc;
      glow.setAlpha(65);
      p.setPen(Qt::NoPen);
      p.setBrush(glow);
      p.drawEllipse(pts[i], 14.0, 14.0);

      p.setBrush(mc);
      p.setPen(QPen(fg, 1.2));
      p.drawEllipse(pts[i], 6.0, 6.0);

      QString snippet = QString::fromStdString(arke::storyToPlain(mem.story)).simplified().left(24);
      if (snippet.length() == 24) snippet += "...";
      p.setPen(fg);
      p.drawText(QRectF(pts[i].x() - 75, pts[i].y() + 12, 150, 18), Qt::AlignCenter, snippet);

      hits_.push_back({pts[i], mem.id, mem.story});
    }
  }

  void mouseMoveEvent(QMouseEvent* ev) override {
    for (const auto& h : hits_) {
      double dx = ev->position().x() - h.pt.x();
      double dy = ev->position().y() - h.pt.y();
      if (dx * dx + dy * dy <= 225.0) {
        setCursor(Qt::PointingHandCursor);
        QToolTip::showText(ev->globalPosition().toPoint(),
                           QString::fromStdString(arke::storyToPlain(h.story)).left(100), this);
        return;
      }
    }
    setCursor(Qt::ArrowCursor);
  }

  void mousePressEvent(QMouseEvent* ev) override {
    for (const auto& h : hits_) {
      double dx = ev->position().x() - h.pt.x();
      double dy = ev->position().y() - h.pt.y();
      if (dx * dx + dy * dy <= 225.0) {
        emit memoryClicked(QString::fromStdString(h.id));
        return;
      }
    }
  }

private:
  struct Hit {
    QPointF pt;
    std::string id;
    std::string story;
  };
  arke::ThemeConfig theme_;
  std::vector<arke::Memory> memories_;
  std::unordered_map<std::string, arke::MoodDefinition> moodMap_;
  std::vector<Hit> hits_;
};

} // namespace arke_qt
