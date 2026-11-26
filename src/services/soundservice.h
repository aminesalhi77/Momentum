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
    // Coach voice: short spoken cues through the system text-to-speech (no-op without Qt
    // TextToSpeech). While speaking, other apps' music is ducked when setDuckMusic(true).
    void setVoiceEnabled(bool on) { m_voice = on; }
    bool voiceEnabled() const { return m_voice; }
    void setDuckMusic(bool on) { m_duck = on; }
    void say(const QString &text);
    void setVoiceLocale(const QString &lang);
    static bool voiceAvailable();

private:
    QString ensureFile(const QString &name);
    QString m_dir;
    bool m_enabled = true;
    double m_volume = 0.7;
    bool m_voice = true, m_duck = true;
    QObject *m_tts = nullptr;
    QString m_lang;
    QHash<QString, QSoundEffect *> m_fx;
};

} // namespace mom
