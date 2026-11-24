// src/services/soundservice.h — sound design hooks. Tones are synthesised to WAV at startup
// (no bundled assets). Drop files named tick.wav, go.wav, rest.wav, levelup.wav, trophy.wav or
// click.wav into <data dir>/sounds to override them. Without Qt Multimedia everything is a no-op.
#pragma once

#include <QHash>
#include <QObject>

class QSoundEffect;

namespace mom {

class SoundService : public QObject {
    Q_OBJECT
public:
    explicit SoundService(const QString &dataDir, QObject *parent = nullptr);
    void setEnabled(bool on) { m_enabled = on; }
    void setVolume(double v);
    void play(const QString &name);
    static bool available();

private:
    QString ensureFile(const QString &name);
    QString m_dir;
    bool m_enabled = true;
    double m_volume = 0.7;
    QHash<QString, QSoundEffect *> m_fx;
};

} // namespace mom
