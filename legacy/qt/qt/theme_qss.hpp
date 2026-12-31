#pragma once

#include <QColor>
#include <QString>
#include "../../../src/core/types.hpp"

namespace arke_qt {

inline QColor qcolor(const std::string& hex, const QColor& fallback = QColor("#000000")) {
  QColor c(QString::fromStdString(hex));
  return c.isValid() ? c : fallback;
}

inline QString buildAppStylesheet(const arke::ThemeConfig& t) {
  QString bg = QString::fromStdString(t.bg);
  QString bg2 = QString::fromStdString(t.bg2);
  QString fg = QString::fromStdString(t.fg);
  QString fgMuted = QString::fromStdString(t.fgMuted);
  QString accent = QString::fromStdString(t.accent);
  QString line = QString::fromStdString(t.line);
  QString onAccent = QString::fromStdString(arke::contrastOnAccent(t.accent));
  QString hoverBg = QString::fromStdString(arke::mixHex(t.bg2, t.accent, 0.16));
  QString cardBg = QString::fromStdString(arke::mixHex(t.bg2, t.bg, 0.35));

  return QString(R"(
    QMainWindow, QDialog, QWidget#ArkeRoot {
      background-color: %1;
      color: %3;
      font-family: "JetBrains Mono", "Cascadia Mono", "DejaVu Sans Mono", monospace;
    }
    QWidget {
      color: %3;
      selection-background-color: %5;
      selection-color: %7;
    }
    QFrame#Card, QFrame#Panel {
      background-color: %2;
      border: 1px solid %6;
      border-radius: 10px;
    }
    QFrame#MemoryCard {
      background-color: %9;
      border: 1px solid %6;
      border-radius: 10px;
    }
    QFrame#MemoryCard:hover {
      border: 1px solid %5;
      background-color: %8;
    }
    QLabel {
      background: transparent;
      color: %3;
    }
    QLabel#MutedLabel {
      color: %4;
    }
    QLabel#AccentLabel {
      color: %5;
    }
    QPushButton {
      background-color: %2;
      color: %3;
      border: 1px solid %6;
      border-radius: 7px;
      padding: 6px 12px;
      font-size: 12px;
    }
    QPushButton:hover {
      border: 1px solid %5;
      background-color: %8;
    }
    QPushButton:pressed {
      background-color: %6;
    }
    QPushButton#PrimaryBtn {
      background-color: %5;
      color: %7;
      border: 1px solid %5;
      font-weight: bold;
    }
    QPushButton#PillActive {
      background-color: %5;
      color: %7;
      border: 1px solid %5;
      border-radius: 14px;
      padding: 4px 11px;
      font-weight: bold;
    }
    QPushButton#PillBtn {
      background-color: %2;
      color: %4;
      border: 1px solid %6;
      border-radius: 14px;
      padding: 4px 11px;
    }
    QPushButton#PillBtn:hover {
      color: %3;
      border-color: %5;
    }
    QPushButton#DangerBtn {
      background-color: transparent;
      color: #ef6f7a;
      border: 1px solid #ef6f7a;
    }
    QPushButton#DangerBtn:hover {
      background-color: #ef6f7a;
      color: #111111;
    }
    QLineEdit, QTextEdit, QPlainTextEdit, QComboBox {
      background-color: %1;
      color: %3;
      border: 1px solid %6;
      border-radius: 7px;
      padding: 6px 9px;
      font-size: 12px;
    }
    QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus, QComboBox:focus {
      border: 1px solid %5;
    }
    QComboBox QAbstractItemView {
      background-color: %2;
      color: %3;
      border: 1px solid %6;
      selection-background-color: %5;
      selection-color: %7;
    }
    QCheckBox {
      spacing: 8px;
      color: %3;
      font-size: 12px;
    }
    QCheckBox::indicator {
      width: 16px;
      height: 16px;
      border-radius: 4px;
      border: 1px solid %6;
      background-color: %1;
    }
    QCheckBox::indicator:checked {
      background-color: %5;
      border: 1px solid %5;
    }
    QScrollArea {
      background: transparent;
      border: none;
    }
    QScrollBar:vertical {
      background: %1;
      width: 8px;
      margin: 0px;
    }
    QScrollBar::handle:vertical {
      background: %6;
      border-radius: 4px;
      min-height: 24px;
    }
    QScrollBar::handle:vertical:hover {
      background: %5;
    }
    QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
      height: 0px;
    }
    QMenu {
      background-color: %2;
      color: %3;
      border: 1px solid %6;
      padding: 4px;
    }
    QMenu::item:selected {
      background-color: %5;
      color: %7;
      border-radius: 4px;
    }
  )")
      .arg(bg, bg2, fg, fgMuted, accent, line, onAccent, hoverBg, cardBg);
}

} // namespace arke_qt
