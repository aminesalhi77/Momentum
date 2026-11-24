// src/theme/theme.cpp
#include "theme.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>

namespace mom {

namespace {
// Style sheets can only reference images by path, so the check-mark glyph is drawn here and cached
// as a small PNG in the temp folder.
QString checkGlyphPath(const QColor &color)
{
    const QString dir = QDir::tempPath() + QStringLiteral("/momentum-ui");
    QDir().mkpath(dir);
    const QString path = dir + QStringLiteral("/check-%1.png").arg(color.name(QColor::HexRgb).mid(1));
    if (QFile::exists(path)) return path;
    QImage img(48, 48, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath tick;
    tick.moveTo(11, 25);
    tick.lineTo(20, 34);
    tick.lineTo(37, 14);
    p.setPen(QPen(color, 6.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(tick);
    p.end();
    img.save(path, "PNG");
    return path;
}
} // namespace

Theme &Theme::instance()
{
    static Theme t;
    return t;
}

Theme::Theme() { build(); }

Theme::Mode Theme::modeFromKey(const QString &k)
{
    if (k == QLatin1String("light")) return Mode::Light;
    if (k == QLatin1String("contrast")) return Mode::HighContrast;
    return Mode::Dark;
}

void Theme::configure(Mode mode, double fontScale, bool reduceMotion)
{
    m_mode = mode;
    m_scale = qBound(0.85, fontScale, 1.5);
    m_reduceMotion = reduceMotion;
    build();
    apply();
    emit changed();
}

void Theme::build()
{
    ThemeTokens &t = m_t;
    switch (m_mode) {
    case Mode::Dark:
        t.bg = QColor(0x060A13); t.bgAlt = QColor(0x0A101D); t.surface = QColor(0x0F1626); t.surface2 = QColor(0x151E32);
        t.surfaceHover = QColor(0x1C2740); t.border = QColor(0x1A2337); t.borderStrong = QColor(0x2A3550);
        t.text = QColor(0xF5F7FB); t.textMuted = QColor(0x9AA6BC); t.textFaint = QColor(0x66728C);
        // brand crimson from the official skull-dumbbell badge
        t.accent = QColor(0xF0303F); t.accentHover = QColor(0xFF5464); t.accentText = QColor(0xFFFFFF);
        t.success = QColor(0x34D399); t.danger = QColor(0xFB7185); t.info = QColor(0x60A5FA); t.focus = QColor(0xFF6B78);
        break;
    case Mode::Light:
        t.bg = QColor(0xF4F6FA); t.bgAlt = QColor(0xEEF1F6); t.surface = QColor(0xFFFFFF); t.surface2 = QColor(0xF3F5F9);
        t.surfaceHover = QColor(0xE7EBF2); t.border = QColor(0xE3E7EE); t.borderStrong = QColor(0xCBD3DF);
        t.text = QColor(0x0F172A); t.textMuted = QColor(0x475569); t.textFaint = QColor(0x94A3B8);
        t.accent = QColor(0xD01B2D); t.accentHover = QColor(0xB3142A); t.accentText = QColor(0xFFFFFF);
        t.success = QColor(0x059669); t.danger = QColor(0xDC2626); t.info = QColor(0x2563EB); t.focus = QColor(0xB45309);
        break;
    case Mode::HighContrast:
        t.bg = QColor(Qt::black); t.bgAlt = QColor(Qt::black); t.surface = QColor(Qt::black); t.surface2 = QColor(0x111111);
        t.surfaceHover = QColor(0x1F1F1F); t.border = QColor(0xFFFFFF); t.borderStrong = QColor(0xFFFFFF);
        t.text = QColor(0xFFFFFF); t.textMuted = QColor(0xFFFFFF); t.textFaint = QColor(0xE5E5E5);
        t.accent = QColor(0xFFD400); t.accentHover = QColor(0xFFF07A); t.accentText = QColor(Qt::black);
        t.success = QColor(0x00FF7F); t.danger = QColor(0xFF4D4D); t.info = QColor(0x5CC8FF); t.focus = QColor(0x00FFFF);
        break;
    }
}

QString Theme::styleSheet() const
{
    const ThemeTokens &t = m_t;
    auto c = [](const QColor &x) { return x.name(QColor::HexArgb); };
    auto rgba = [](QColor x, double a) { x.setAlphaF(a); return x.name(QColor::HexArgb); };
    const bool hc = m_mode == Mode::HighContrast;
    const bool dark = m_mode == Mode::Dark;
    QString s = QStringLiteral(R"(
* { color: %TEXT%; font-size: %FB%px; }
QWidget#AppRoot, QDialog, QWizard, QWizardPage { background: %BG%; }
QWidget[page="true"] { background: transparent; }
QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; border: none; }
QToolTip { background: %SURF2%; color: %TEXT%; border: 1px solid %HAIRS%; border-radius: 8px; padding: 7px 10px; }

QLabel[role="display"] { font-family: "Inter Display"; font-size: %FD%px; font-weight: 800; letter-spacing: -1.4px; }
QLabel[role="h1"] { font-family: "Inter Display"; font-size: %FH1%px; font-weight: 800; letter-spacing: -0.8px; }
QLabel[role="h2"] { font-family: "Inter Display"; font-size: %FH2%px; font-weight: 700; letter-spacing: -0.4px; }
QLabel[role="title"] { font-size: %FT%px; font-weight: 700; letter-spacing: -0.2px; }
QLabel[role="muted"] { color: %MUTED%; }
QLabel[role="faint"] { color: %FAINT%; font-size: %FS%px; }
QLabel[role="eyebrow"] { color: %MUTED%; font-size: %FC%px; font-weight: 700; letter-spacing: 1.6px; }
QLabel[role="accent"] { color: %ACCENT%; font-weight: 700; }
QLabel[role="danger"] { color: %DANGER%; }
QLabel[role="stat"] { font-family: "Inter Display"; font-size: %FH2%px; font-weight: 800; }
QLabel[role="statstrip"] { color: %MUTED%; font-size: %FS%px; padding-top: 4px; }

QFrame[card="true"] { background: %SURF%; border: 1px solid %HAIR%; border-radius: %RXL%px; }
QFrame[card="soft"] { background: %SURFSOFT%; border: 1px solid %HAIR%; border-radius: %RLG%px; }
QFrame[card="hero"] { background: %HERO%; border: 1px solid %HAIRS%; border-radius: 28px; }
QFrame[sidebar="true"] { background: %SIDEBAR%; border-right: 1px solid %HAIR%; }
QFrame[divider="true"] { background: %HAIR%; max-height: 1px; min-height: 1px; border: none; }
QFrame[bottombar="true"] { background: %SIDEBAR%; border-top: 1px solid %HAIR%; }
QToolButton[tab="true"] { background: transparent; border: none; border-radius: 14px; color: %MUTED%; font-size: %FC%px; font-weight: 600; padding: 6px 2px 4px 2px; }
QToolButton[tab="true"]:checked { color: %ACCENT%; background: %ACCENTSOFT%; }
QToolButton[tab="true"]::menu-indicator { image: none; width: 0px; }
QWidget[compact="true"] QLabel[role="display"] { font-size: %FDC%px; letter-spacing: -0.8px; }
QWidget[compact="true"] QLabel[role="h1"] { font-size: %FH1C%px; letter-spacing: -0.5px; }
QWidget[compact="true"] QFrame[card="hero"] { border-radius: 22px; }
QWidget[compact="true"] QPushButton { min-height: 26px; padding: 11px 16px; }
QWidget[compact="true"] QPushButton[kind="chip"] { min-height: 20px; padding: 8px 14px; }
QWidget[compact="true"] QLineEdit, QWidget[compact="true"] QComboBox, QWidget[compact="true"] QSpinBox, QWidget[compact="true"] QDoubleSpinBox { min-height: 26px; }
QWidget[compact="true"] QSlider::handle:horizontal { width: 22px; height: 22px; margin: -8px 0; border-radius: 11px; }

QPushButton { background: %BTN%; border: 1px solid %HAIRS%; border-radius: %RMD%px; padding: 10px 18px; font-weight: 600; }
QPushButton:hover { background: %BTNH%; border-color: %BORDERS%; }
QPushButton:pressed { background: %SURF%; }
QPushButton:disabled { color: %FAINT%; border-color: %HAIR%; background: transparent; }
QLineEdit:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled, QComboBox:disabled, QDateEdit:disabled, QTimeEdit:disabled { color: %FAINT%; background: transparent; border-color: %HAIR%; }
QLabel:disabled { color: %FAINT%; }
QPushButton:focus { border: 2px solid %FOCUS%; }
QPushButton[kind="primary"] { background: %PRIMARY%; color: %ACCENTTEXT%; border: none; font-weight: 700; padding: 11px 20px; }
QPushButton[kind="primary"]:hover { background: %PRIMARYH%; }
QPushButton[kind="primary"]:pressed { background: %ACCENT%; }
QPushButton[kind="primary"]:disabled { background: %SURF2%; color: %FAINT%; }
QPushButton[kind="primary"]:focus { border: 2px solid %TEXT%; }
QPushButton[kind="ghost"] { background: transparent; border: 1px solid transparent; color: %MUTED%; }
QPushButton[kind="ghost"]:hover { background: %BTNH%; color: %TEXT%; }
QPushButton[kind="danger"] { background: transparent; color: %DANGER%; border: 1px solid %DANGERSOFT%; }
QPushButton[kind="chip"] { background: %BTN%; border: 1px solid %HAIRS%; border-radius: 15px; padding: 6px 14px; font-size: %FS%px; font-weight: 600; color: %MUTED%; }
QPushButton[kind="chip"]:hover { color: %TEXT%; border-color: %BORDERS%; }
QPushButton[kind="chip"]:checked { background: %ACCENTSOFT%; color: %ACCENT%; border-color: %ACCENTLINE%; }
QPushButton[nav="true"] { background: transparent; border: none; border-radius: %RMD%px; padding: 10px 14px; text-align: left; color: %MUTED%; font-weight: 600; }
QPushButton[nav="true"]:hover { background: %BTNH%; color: %TEXT%; }
QPushButton[nav="true"]:checked { background: %ACCENTSOFT%; color: %ACCENT%; font-weight: 700; }
QPushButton[nav="true"]:focus { border: 2px solid %FOCUS%; }

QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QDateEdit, QTimeEdit, QPlainTextEdit {
  background: %FIELD%; border: 1px solid %HAIRS%; border-radius: %RMD%px; padding: 9px 12px; selection-background-color: %ACCENT%; selection-color: %ACCENTTEXT%; }
QLineEdit:hover, QSpinBox:hover, QDoubleSpinBox:hover, QComboBox:hover { border-color: %BORDERS%; }
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus, QDateEdit:focus, QTimeEdit:focus, QPlainTextEdit:focus { border: 1px solid %ACCENT%; background: %FIELDF%; }
QComboBox::drop-down { border: none; width: 26px; }
QComboBox QAbstractItemView { background: %SURF2%; border: 1px solid %HAIRS%; border-radius: 10px; padding: 4px; selection-background-color: %SURFH%; }
QAbstractSpinBox::up-button, QAbstractSpinBox::down-button { width: 18px; border: none; background: transparent; }

QListWidget, QTableWidget, QTreeWidget { background: transparent; border: none; outline: none; }
QListWidget::item { border-radius: %RMD%px; padding: 7px; }
QListWidget::item:hover { background: %BTNH%; }
QListWidget::item:selected { background: %ACCENTSOFT%; color: %TEXT%; }
QHeaderView::section { background: transparent; color: %MUTED%; border: none; border-bottom: 1px solid %HAIR%; padding: 9px 8px; font-weight: 700; font-size: %FS%px; }
QTableWidget::item { padding: 7px; border-bottom: 1px solid %HAIR%; }
QTableWidget::item:selected { background: %ACCENTSOFT%; color: %TEXT%; }

QTabWidget::pane { border: none; }
QTabBar::tab { background: transparent; color: %MUTED%; padding: 10px 18px; border-bottom: 2px solid transparent; font-weight: 600; }
QTabBar::tab:selected { color: %TEXT%; border-bottom: 2px solid %ACCENT%; }
QTabBar::tab:hover { color: %TEXT%; }

QCheckBox { spacing: 10px; }
QCheckBox::indicator { width: 18px; height: 18px; border-radius: 6px; border: 1px solid %BORDERS%; background: %FIELD%; }
QCheckBox::indicator:checked { background: %ACCENT%; border-color: %ACCENT%; image: url("%CHECK%"); }
QSlider::groove:horizontal { height: 6px; background: %TRACK%; border-radius: 3px; }
QSlider::sub-page:horizontal { background: %PRIMARY%; border-radius: 3px; }
QSlider::handle:horizontal { background: %TEXT%; width: 16px; height: 16px; margin: -5px 0; border-radius: 8px; }
QProgressBar { background: %TRACK%; border: none; border-radius: 4px; min-height: 8px; max-height: 8px; text-align: center; color: transparent; }
QProgressBar::chunk { background: %PRIMARY%; border-radius: 4px; }

QScrollBar:vertical { background: transparent; width: 8px; margin: 4px 2px; }
QScrollBar::handle:vertical { background: %HAIRS%; border-radius: 3px; min-height: 36px; }
QScrollBar::handle:vertical:hover { background: %BORDERS%; }
QScrollBar:horizontal { background: transparent; height: 8px; margin: 2px 4px; }
QScrollBar::handle:horizontal { background: %HAIRS%; border-radius: 3px; min-width: 36px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
QMenu { background: %SURF2%; border: 1px solid %HAIRS%; padding: 6px; border-radius: 12px; }
QMenu::item { padding: 8px 18px; border-radius: 8px; }
QMenu::item:selected { background: %SURFH%; }
)");
    const QMap<QString, QString> vars{
        {"TEXT", c(t.text)}, {"MUTED", c(t.textMuted)}, {"FAINT", c(t.textFaint)}, {"BG", c(t.bg)}, {"BGALT", c(t.bgAlt)},
        {"SURF", hc ? c(t.surface) : rgba(t.surface, dark ? 0.78 : 0.92)}, {"SURFSOFT", hc ? c(t.surface) : rgba(t.surface2, 0.55)},
        {"SURF2", c(t.surface2)}, {"SURFH", c(t.surfaceHover)}, {"BORDER", c(t.border)}, {"BORDERS", c(t.borderStrong)},
        {"ACCENT", c(t.accent)}, {"ACCENTH", c(t.accentHover)}, {"ACCENTTEXT", c(t.accentText)},
        {"ACCENTSOFT", rgba(t.accent, hc ? 0.35 : 0.14)}, {"DANGER", c(t.danger)}, {"DANGERSOFT", rgba(t.danger, 0.45)},
        {"FOCUS", c(t.focus)}, {"CHECK", checkGlyphPath(t.accentText)},
        {"ACCENTLINE", rgba(t.accent, hc ? 1.0 : 0.45)},
        // hairlines are translucent so cards read as layered glass over the background glow
        {"HAIR", hc ? c(t.border) : dark ? "rgba(255,255,255,0.06)" : "rgba(15,23,42,0.08)"},
        {"HAIRS", hc ? c(t.border) : dark ? "rgba(255,255,255,0.10)" : "rgba(15,23,42,0.13)"},
        {"BTN", hc ? c(t.surface2) : dark ? "rgba(255,255,255,0.045)" : "rgba(255,255,255,0.9)"},
        {"BTNH", hc ? c(t.surfaceHover) : dark ? "rgba(255,255,255,0.085)" : "rgba(15,23,42,0.05)"},
        {"FIELD", hc ? c(t.bgAlt) : dark ? "rgba(255,255,255,0.035)" : "#FFFFFF"},
        {"FIELDF", hc ? c(t.bgAlt) : dark ? "rgba(255,255,255,0.06)" : "#FFFFFF"},
        {"TRACK", hc ? c(t.border) : dark ? "rgba(255,255,255,0.07)" : "rgba(15,23,42,0.08)"},
        {"SIDEBAR", hc ? c(t.bgAlt) : dark ? "rgba(8,12,22,0.72)" : "rgba(255,255,255,0.75)"},
        {"PRIMARY", hc ? c(t.accent) : QStringLiteral("qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 %1, stop:1 %2)")
                                          .arg(c(t.accentHover), c(dark ? QColor(0xB3121F) : QColor(0x9F1020)))},
        {"PRIMARYH", hc ? c(t.accentHover) : QStringLiteral("qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 %1, stop:1 %2)")
                                           .arg(c(t.accentHover.lighter(110)), c(QColor(0xD61F2E)))},
        {"HERO", hc ? c(t.surface) : dark ? QStringLiteral("qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 %1, stop:0.55 %2, stop:1 %3)")
                                                .arg(c(QColor(0x2A1018)),
                                                     QStringLiteral("rgba(15,22,38,0.92)"), QStringLiteral("rgba(12,26,40,0.92)"))
                                          : QStringLiteral("qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 %1, stop:1 #FFFFFF)")
                                                .arg(c(QColor(0xFFEEF0)))},
        {"FB", QString::number(px(ThemeTokens::fBody))}, {"FS", QString::number(px(ThemeTokens::fSmall))},
        {"FC", QString::number(px(ThemeTokens::fCaption))}, {"FT", QString::number(px(ThemeTokens::fTitle))},
        {"FH2", QString::number(px(ThemeTokens::fH2))}, {"FH1", QString::number(px(ThemeTokens::fH1))},
        {"FD", QString::number(px(ThemeTokens::fDisplay))},
        {"FDC", QString::number(px(30))}, {"FH1C", QString::number(px(24))},
        {"RMD", QString::number(ThemeTokens::rMd)}, {"RLG", QString::number(ThemeTokens::rLg)},
        {"RXL", QString::number(ThemeTokens::rXl)}};
    for (auto it = vars.begin(); it != vars.end(); ++it) s.replace('%' + it.key() + '%', it.value());
    return s;
}

void Theme::registerFonts()
{
    static bool done = false;
    if (done) return;
    done = true;
    // Inter (SIL OFL 1.1), subset to Latin + Romanian, bundled so every platform renders the same
    for (const char *f : {"Inter-Regular", "Inter-Medium", "Inter-SemiBold", "Inter-Bold", "InterDisplay-Bold",
                          "InterDisplay-ExtraBold"})
        QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/%1.otf").arg(QLatin1String(f)));
}

void Theme::apply()
{
    auto *app = qobject_cast<QApplication *>(QCoreApplication::instance());
    if (!app) return;
    registerFonts();
    QFont f;
    f.setFamilies({"Inter", "Segoe UI", "SF Pro Text", "Cantarell", "Noto Sans", "DejaVu Sans"});
    f.setHintingPreference(QFont::PreferNoHinting);
    f.setPixelSize(px(ThemeTokens::fBody));
    app->setFont(f);
    QPalette pal = app->palette();
    pal.setColor(QPalette::Window, m_t.bg);
    pal.setColor(QPalette::WindowText, m_t.text);
    pal.setColor(QPalette::Base, m_t.bgAlt);
    pal.setColor(QPalette::Text, m_t.text);
    pal.setColor(QPalette::Button, m_t.surface2);
    pal.setColor(QPalette::ButtonText, m_t.text);
    pal.setColor(QPalette::Highlight, m_t.accent);
    pal.setColor(QPalette::HighlightedText, m_t.accentText);
    pal.setColor(QPalette::ToolTipBase, m_t.surface2);
    pal.setColor(QPalette::ToolTipText, m_t.text);
    pal.setColor(QPalette::PlaceholderText, m_t.textFaint);
    app->setPalette(pal);
    app->setStyleSheet(styleSheet());
}

} // namespace mom
