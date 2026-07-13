#ifndef MEDICALSTYLE_H
#define MEDICALSTYLE_H

#include <QColor>
#include <QString>

/**
 * Medical color scheme and styling constants - Dark Theme
 * Enhanced for professional, industry-ready appearance
 */
namespace MedicalStyle {
// ============================================================================
// Core Theme Colors - Change these to retheme the entire application
// ============================================================================

// Primary accent color (Curious Blue family)
inline const QString TEAL = "#2D9CDB";         // Curious Blue (primary)
inline const QString TEAL_MUTED = "#2185C5";   // Darker muted state
inline const QString TEAL_HOVER = "#56CCF2";   // Lighter hover
inline const QString TEAL_PRESSED = "#2185C5"; // Pressed state
inline const QString TEAL_SOFT = "#75D1F5";    // Softer variant

// Semantic aliases for backward compatibility
inline const QString SUCCESS = "#2D9CDB"; // Blue (replacing teal)
inline const QString WARNING = "#ffa726"; // Amber warning
inline const QString ERROR = "#ef5350";   // Red error
inline const QString INFO = "#a0a0a0";    // Grey info

// ============================================================================
// Background Colors - Darker to lighter
// ============================================================================
inline const QString BACKGROUND_DARKEST = "#000000"; // Pure black (tables)
inline const QString BACKGROUND_DARK = "#050505";    // Menu/navbar
inline const QString BACKGROUND_INPUT = "#080808";   // Input field bg
inline const QString SURFACE_DARK = "#0a0a0a";       // Header areas
inline const QString BACKGROUND_MEDIUM = "#0d0d0d";  // Panel backgrounds
inline const QString BACKGROUND = "#181818";         // Main window bg
inline const QString SURFACE = "#202020";            // Elevated surfaces
inline const QString PRIMARY = "#252525";            // Cards
inline const QString SECONDARY = "#353535";          // Secondary surfaces

// ============================================================================
// Border Colors
// ============================================================================
inline const QString BORDER_DARK = "#1a1a1a";   // Dark borders
inline const QString BORDER_MEDIUM = "#333333"; // Medium borders
inline const QString BORDER = "#404040";        // Standard border
inline const QString BORDER_LIGHT = "#505050";  // Table/grid borders

// ============================================================================
// Text Colors
// ============================================================================
inline const QString TEXT_PRIMARY = "#ececec";   // Main text
inline const QString TEXT_WHITE = "#ffffff";     // Pure white text
inline const QString TEXT_SECONDARY = "#909090"; // Secondary text
inline const QString TEXT_MUTED = "#888888";     // Muted labels
inline const QString TEXT_INACTIVE = "#4a4a4a";  // Inactive buttons
inline const QString TEXT_DIM = "#555555";       // Very dim
inline const QString TEXT_DARKER = "#666666";    // Disabled state
inline const QString TEXT_DARKEST = "#3a3a3a";   // Very subtle

// ============================================================================
// Action Colors
// ============================================================================
inline const QString ORANGE = "#ff9500";     // Warning/Register
inline const QString ORANGE_BG = "#2a2010";  // Orange bg tint
inline const QString RED_HOVER = "#ff3333";  // Delete hover
inline const QString RED_ACTIVE = "#e53935"; // Stop button hover

// Legacy aliases
inline const QString BUTTON_HOVER = "#00d4aa";
inline const QString ACCENT = "#00d4aa";
inline const QString SHADOW = "#000000";

// Helper function to get QColor from hex string
inline QColor toColor(const QString &hex) { return QColor(hex); }

// Get main window stylesheet
inline QString getMainWindowStyleSheet() {
  return QString(R"(
            QMainWindow {
                background-color: %1;
            }
            QLabel {
                color: %2;
                font-family: "Segoe UI", Arial, sans-serif;
            }
            QGroupBox {
                color: %2;
                border: 3px solid %3;
                border-radius: 12px;
                margin-top: 14px;
                font-weight: bold;
                font-size: 13pt;
                padding: 22px 18px 18px 18px;
                background-color: %4;
            }
            QGroupBox::title {
                subcontrol-origin: margin;
                subcontrol-position: top left;
                left: 20px;
                top: 4px;
                padding: 0 8px;
                background-color: %4;
            }
            QScrollArea {
                border: none;
                background-color: %1;
            }
            QScrollBar:vertical {
                border: none;
                background-color: %4;
                width: 12px;
                border-radius: 6px;
            }
            QScrollBar::handle:vertical {
                background-color: %3;
                min-height: 30px;
                border-radius: 6px;
            }
            QScrollBar::handle:vertical:hover {
                background-color: %5;
            }
            QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
                border: none;
                background: none;
            }
            QScrollBar:horizontal {
                border: none;
                background-color: %4;
                height: 12px;
                border-radius: 6px;
            }
            QScrollBar::handle:horizontal {
                background-color: %3;
                min-width: 30px;
                border-radius: 6px;
            }
            QScrollBar::handle:horizontal:hover {
                background-color: %5;
            }
            QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
                border: none;
                background: none;
            }
        )")
      .arg(BACKGROUND, TEXT_PRIMARY, BORDER, SURFACE, SUCCESS);
}

// Get button stylesheet
inline QString getButtonStyleSheet(const QString &bgColor) {
  return QString(R"(
            QPushButton {
                background-color: %1;
                color: %2;
                border: 2px solid %3;
                border-radius: 8px;
                padding: 8px 14px;
                font-family: "Segoe UI", Arial, sans-serif;
                font-weight: 600;
                font-size: 12pt;
            }
            QPushButton:hover {
                background-color: %6;
                border: 2px solid %4;
                color: %4;
            }
            QPushButton:pressed {
                background-color: %5;
                border: 2px solid %4;
                color: %4;
            }
            QPushButton:disabled {
                background-color: %6;
                color: %7;
                border: 2px solid %3;
            }
        )")
      .arg(bgColor, TEXT_PRIMARY, BORDER, SUCCESS, BACKGROUND, SURFACE,
           TEXT_SECONDARY);
}

// Get console stylesheet
inline QString getConsoleStyleSheet() {
  return QString(R"(
            QTextEdit {
                background-color: %1;
                color: %2;
                border: 3px solid %3;
                border-radius: 10px;
                padding: 14px;
                font-family: "Consolas", "Courier New", monospace;
                font-size: 12pt;
                selection-background-color: %4;
            }
        )")
      .arg(BACKGROUND, TEXT_PRIMARY, BORDER, SUCCESS);
}

// Get table stylesheet
inline QString getTableStyleSheet() {
  return QString(R"(
            QTableWidget {
                background-color: %1;
                alternate-background-color: %1;
                color: %2;
                border: 3px solid %3;
                border-radius: 10px;
                gridline-color: %3;
                font-family: "Segoe UI", Arial, sans-serif;
                font-size: 12pt;
            }
            QTableWidget::item {
                padding: 10px 14px;
                border: 2px solid %3;
                background-color: transparent;
            }
            QTableWidget::item:selected {
                background-color: %4;
                color: %1;
            }
            QHeaderView::section {
                background-color: %5;
                color: %2;
                padding: 12px 14px;
                border: 3px solid %3;
                font-weight: bold;
                font-size: 12pt;
            }
        )")
      .arg(BACKGROUND, TEXT_PRIMARY, BORDER, SUCCESS, PRIMARY);
}

// Get input field (QLineEdit) stylesheet
inline QString getInputStyleSheet() {
  return QString(R"(
            QLineEdit {
                background-color: %1;
                color: %2;
                border: 3px solid %3;
                border-radius: 6px;
                padding: 6px 10px;
                font-family: "Segoe UI", Arial, sans-serif;
                font-size: 12pt;
                selection-background-color: %4;
            }
            QLineEdit:focus {
                border: 3px solid %4;
                background-color: %5;
            }
            QLineEdit:disabled {
                background-color: %1;
                color: %6;
                border: 3px solid %3;
            }
        )")
      .arg(SURFACE, TEXT_PRIMARY, BORDER, SUCCESS, BACKGROUND, TEXT_SECONDARY);
}

// Get status label stylesheet with visual indicator
inline QString
getStatusLabelStyleSheet(const QString &indicatorColor = SUCCESS) {
  return QString(R"(
            QLabel {
                color: %1;
                font-family: "Segoe UI", Arial, sans-serif;
                font-size: 12pt;
                font-weight: 500;
                padding: 12px 18px;
                background-color: %2;
                border: 3px solid %3;
                border-radius: 8px;
                min-height: 24px;
            }
        )")
      .arg(TEXT_PRIMARY, SURFACE, indicatorColor);
}

} // namespace MedicalStyle

// ============================================================================
// Additional Stylesheet Helpers in MedicalStyle namespace
// ============================================================================
namespace MedicalStyle {

// Primary action button (teal filled)
inline QString getPrimaryButtonStyleSheet() {
  return QString(R"(
    QPushButton {
      background-color: %1;
      color: %2;
      border: none;
      border-radius: 4px;
      font-weight: bold;
      font-size: 13px;
      letter-spacing: 1px;
    }
    QPushButton:hover {
      background-color: %3;
      color: %1;
      border: 1px solid %1;
    }
    QPushButton:disabled {
      background-color: %4;
      color: %5;
    }
  )")
      .arg(TEAL, BACKGROUND_DARKEST, BORDER_DARK, BORDER_MEDIUM, TEXT_DARKER);
}

// Toggle button (checkable, changes background when checked) - matches
// secondary format
inline QString getToggleButtonStyleSheet() {
  return QString(R"(
    QPushButton {
      background-color: transparent;
      color: %1;
      border: 2px solid %2;
      border-radius: 6px;
      font-size: 13px;
      font-weight: bold;
      letter-spacing: 1px;
    }
    QPushButton:checked {
      background-color: %3;
      color: %4;
      border-color: %3;
    }
    QPushButton:hover {
      color: %3;
      border-color: %3;
    }
    QPushButton:checked:hover {
      background-color: %5;
      color: %4;
      border-color: %5;
    }
  )")
      .arg(TEXT_MUTED, BORDER_MEDIUM, TEAL, BACKGROUND_DARKEST, TEAL_HOVER);
}

// RMS/metric display label
inline QString getRmsLabelStyleSheet() {
  return QString(R"(
    color: %1;
    background-color: %2;
    padding: 15px;
    border: 2px solid %3;
    border-radius: 8px;
    letter-spacing: 2px;
    font-size: 20px;
  )")
      .arg(TEAL, BACKGROUND_DARKEST, BORDER_MEDIUM);
}

// Secondary/outline button (transparent with border)
inline QString getSecondaryButtonStyleSheet() {
  return QString(R"(
    QPushButton {
      background-color: transparent;
      color: %1;
      border: 2px solid %2;
      border-radius: 6px;
      font-size: 13px;
      font-weight: bold;
      letter-spacing: 1px;
    }
    QPushButton:hover {
      color: %3;
      border-color: %3;
    }
  )")
      .arg(TEXT_MUTED, BORDER, TEAL);
}

// Stop/danger button (red)
inline QString getDangerButtonStyleSheet() {
  return QString(R"(
    QPushButton {
      background-color: %1;
      color: %2;
      border: none;
      border-radius: 4px;
      font-weight: bold;
      font-size: 13px;
    }
    QPushButton:hover {
      background-color: %3;
    }
    QPushButton:disabled {
      background-color: %4;
      color: %5;
    }
  )")
      .arg(ERROR, TEXT_WHITE, RED_ACTIVE, BORDER_MEDIUM, TEXT_DARKER);
}

// Navigation step button - inactive state
inline QString getNavButtonInactiveStyleSheet() {
  return QString(R"(
    QPushButton {
      background-color: transparent;
      color: %1;
      border: none;
      padding: 12px 22px;
      font-weight: 600;
      font-size: 12pt;
      letter-spacing: 1px;
    }
    QPushButton:hover {
      color: %2;
    }
  )")
      .arg(TEXT_INACTIVE, TEXT_MUTED);
}

// Navigation step button - active state
inline QString getNavButtonActiveStyleSheet() {
  return QString(R"(
    QPushButton {
      background-color: transparent;
      color: %1;
      border: none;
      border-bottom: 3px solid %1;
      padding: 12px 22px;
      font-weight: 600;
      font-size: 12pt;
      letter-spacing: 1px;
    }
  )")
      .arg(TEAL);
}

// Navigation step button - completed state
inline QString getNavButtonCompletedStyleSheet() {
  return QString(R"(
    QPushButton {
      background-color: transparent;
      color: %1;
      border: none;
      padding: 12px 22px;
      font-weight: 600;
      font-size: 12pt;
      letter-spacing: 1px;
    }
    QPushButton:hover {
      color: %2;
    }
  )")
      .arg(TEAL_MUTED, TEAL_HOVER);
}

// Navigation arrow button
inline QString getNavArrowStyleSheet() {
  return QString(R"(
    QPushButton {
      background-color: transparent;
      color: %1;
      border: none;
      font-size: 48px;
      font-weight: bold;
      padding: 0px;
    }
    QPushButton:hover {
      color: %2;
      background-color: rgba(45, 156, 219, 0.05);
    }
    QPushButton:pressed {
      color: %3;
    }
    QPushButton:disabled {
      color: %4;
    }
  )")
      .arg(TEXT_DARKEST, TEAL, TEAL_PRESSED, BORDER_DARK);
}

// Panel/card background
inline QString getPanelStyleSheet() {
  return QString(
             "background-color: %1; border: 1px solid %2; border-radius: 12px;")
      .arg(BACKGROUND_MEDIUM, BORDER_DARK);
}

// Header area
inline QString getHeaderStyleSheet() {
  return QString("background-color: %1; border-radius: 8px; padding: 10px;")
      .arg(SURFACE_DARK);
}

// Compact input field for inline use
inline QString getCompactInputStyleSheet() {
  return QString(R"(
    QLineEdit {
      background-color: %1;
      color: %2;
      border: 1px solid %3;
      border-radius: 4px;
      padding: 8px 12px;
      font-size: 14px;
    }
  )")
      .arg(BACKGROUND_INPUT, TEXT_PRIMARY, BORDER_MEDIUM);
}

// Menu bar styling
inline QString getMenuBarStyleSheet() {
  return QString(R"(
    QMenuBar {
      background-color: %1;
      color: %2;
      padding: 2px 8px;
      font-size: 11px;
      font-weight: bold;
    }
    QMenuBar::item {
      padding: 4px 12px;
      background: transparent;
    }
    QMenuBar::item:selected {
      color: %3;
      background-color: transparent;
    }
    QMenuBar::item:pressed {
      color: %3;
    }
    QMenu {
      background-color: %4;
      color: %2;
      border: 1px solid %5;
      border-radius: 6px;
      padding: 4px;
      font-size: 11px;
    }
    QMenu::item {
      padding: 6px 24px;
      margin: 2px 4px;
      border-radius: 4px;
    }
    QMenu::item:selected {
      background-color: %5;
      color: %3;
    }
    QMenu::separator {
      height: 1px;
      background-color: %5;
      margin: 4px 8px;
    }
  )")
      .arg(BACKGROUND_DARK, TEXT_MUTED, TEAL, BACKGROUND_MEDIUM, BORDER_DARK);
}

// Navigation bar styling
inline QString getNavBarStyleSheet() {
  return QString("background-color: %1; border-bottom: 2px solid %2;")
      .arg(BACKGROUND_DARK, BORDER_DARK);
}

// Title/header text styling
inline QString getTitleStyleSheet() {
  return QString("color: %1; font-size: 18px; font-weight: bold; "
                 "letter-spacing: 2px;")
      .arg(TEAL);
}

// Section header styling
inline QString getSectionTitleStyleSheet() {
  return QString("color: %1; font-size: 14px; font-weight: bold; "
                 "letter-spacing: 1px;")
      .arg(TEAL);
}

// Muted label styling
inline QString getMutedLabelStyleSheet() {
  return QString("color: %1; font-size: 14px; font-weight: bold;")
      .arg(TEXT_MUTED);
}

// Mode toggle button - offline state
inline QString getModeButtonOfflineStyleSheet() {
  return QString(R"(
    QPushButton {
      background-color: %1;
      color: %2;
      border: 1px solid %3;
      border-radius: 4px;
      padding: 6px 12px;
      font-size: 11px;
      font-weight: bold;
      letter-spacing: 1px;
    }
    QPushButton:hover {
      border-color: %4;
      color: %4;
    }
  )")
      .arg(BORDER_DARK, TEXT_MUTED, BORDER_MEDIUM, TEAL);
}

// Mode toggle button - online state
inline QString getModeButtonOnlineStyleSheet() {
  return QString(R"(
    QPushButton {
      background-color: rgba(45, 156, 219, 0.15);
      color: %1;
      border: 1px solid %1;
      border-radius: 4px;
      padding: 6px 12px;
      font-size: 11px;
      font-weight: bold;
      letter-spacing: 1px;
    }
    QPushButton:hover {
      background-color: rgba(45, 156, 219, 0.25);
    }
  )")
      .arg(TEAL);
}

// Orange/warning button (for Register buttons)
inline QString getWarningButtonStyleSheet() {
  return QString(R"(
    QPushButton {
      background-color: transparent;
      color: %1;
      border: 2px solid %1;
      border-radius: 6px;
      font-size: 13px;
      font-weight: bold;
      letter-spacing: 1px;
    }
    QPushButton:hover {
      background-color: %1;
      color: %2;
    }
  )")
      .arg(ORANGE, BACKGROUND_DARKEST);
}

// Image preview placeholder
inline QString getPreviewPlaceholderStyleSheet() {
  return QString(R"(
    QLabel {
      background-color: %1;
      border: 2px solid %2;
      border-radius: 8px;
      color: %3;
      font-size: 14px;
      letter-spacing: 2px;
    }
  )")
      .arg(BACKGROUND_INPUT, BORDER, TEXT_DIM);
}

// Config bar styling
inline QString getConfigBarStyleSheet() {
  return QString(
             "background-color: %1; border-radius: 8px; border: 1px solid %2;")
      .arg(BACKGROUND_MEDIUM, BORDER_DARK);
}

// Comparison table styling
inline QString getComparisonTableStyleSheet() {
  return QString(R"(
    QTableWidget {
      background-color: %1;
      gridline-color: %2;
      border: 2px solid %2;
      border-radius: 10px;
    }
    QTableWidget::item {
      padding: 6px;
    }
    QHeaderView::section {
      background-color: %1;
      color: %3;
      padding: 8px;
      border: 2px solid %2;
      font-weight: bold;
    }
  )")
      .arg(BACKGROUND_DARKEST, BORDER_LIGHT, TEXT_WHITE);
}

// Logo text styling
inline QString getLogoStyleSheet() {
  return QString("color: %1; font-size: 15px; font-weight: bold; "
                 "font-family: 'Consolas', 'Courier New'; letter-spacing: 2px;")
      .arg(TEAL);
}

// Status dot styling
inline QString getStatusDotStyleSheet(const QString &color = TEAL) {
  return QString("color: %1; font-size: 14px; padding-right: 8px;").arg(color);
}

// Status text styling
inline QString getStatusTextStyleSheet() {
  return QString("color: %1; font-size: 13px; font-weight: bold; "
                 "font-family: 'Consolas'; letter-spacing: 1px;")
      .arg(TEXT_MUTED);
}

} // namespace MedicalStyle

#endif // MEDICALSTYLE_H
