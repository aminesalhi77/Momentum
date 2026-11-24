// src/theme/theme.h — design tokens (colour, spacing, radius, type) + the generated stylesheet.
// Every widget reads colours from here; nothing hard-codes a hex value outside the art layer.
#pragma once

#include <QColor>
#include <QObject>
#include <QString>

namespace mom {

struct ThemeTokens {
    // colour
    QColor bg, bgAlt, surface, surface2, surfaceHover, border, borderStrong;
    QColor text, textMuted, textFaint;
    QColor accent, accentHover, accentText, success, danger, info, focus;
    // spacing scale (px)
    static constexpr int s1 = 4, s2 = 8, s3 = 12, s4 = 16, s5 = 24, s6 = 32, s7 = 48;
    // radius
    static constexpr int rSm = 8, rMd = 12, rLg = 16, rXl = 24;
    // type scale (px, before font scaling)
    static constexpr int fCaption = 11, fSmall = 12, fBody = 14, fTitle = 18, fH2 = 24, fH1 = 32, fDisplay = 44;
};

class Theme : public QObject {
    Q_OBJECT
public:
    enum class Mode { Dark, Light, HighContrast };

    static Theme &instance();
    Mode mode() const { return m_mode; }
    double fontScale() const { return m_scale; }
    bool reduceMotion() const { return m_reduceMotion; }
    const ThemeTokens &t() const { return m_t; }
    int px(int base) const { return qRound(base * m_scale); }
    int animMs(int ms) const { return m_reduceMotion ? 0 : ms; }

    void configure(Mode mode, double fontScale, bool reduceMotion);
    void apply();                       // installs stylesheet + palette + default font on qApp
    QString styleSheet() const;
    static Mode modeFromKey(const QString &k);
    static void registerFonts();

signals:
    void changed();

private:
    Theme();
    void build();
    Mode m_mode = Mode::Dark;
    double m_scale = 1.0;
    bool m_reduceMotion = false;
    ThemeTokens m_t;
};

inline const ThemeTokens &tok() { return Theme::instance().t(); }

} // namespace mom
