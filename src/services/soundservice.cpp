// src/services/soundservice.cpp
#include "soundservice.h"

#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QUrl>
#include <QtMath>

#ifdef MOMENTUM_HAVE_MULTIMEDIA
#include <QSoundEffect>
#endif
#ifdef MOMENTUM_HAVE_SPEECH
#include <QTextToSpeech>
#endif
#include "platform.h"

namespace mom {

namespace {

struct Note { double freq, start, dur, gain; };

// Renders a list of notes (soft attack, exponential decay, a touch of 2nd harmonic) to 16-bit PCM WAV.
QByteArray synth(const QVector<Note> &notes, double total)
{
    const int rate = 44100;
    const int n = int(total * rate);
    QVector<double> buf(n, 0.0);
    for (const Note &note : notes) {
        const int s0 = int(note.start * rate), len = int(note.dur * rate);
        for (int i = 0; i < len && s0 + i < n; ++i) {
            const double t = double(i) / rate;
            const double env = qMin(1.0, t / 0.006) * std::exp(-t * 5.0 / note.dur);
            const double w = std::sin(2 * M_PI * note.freq * t) + 0.25 * std::sin(4 * M_PI * note.freq * t);
            buf[s0 + i] += w * env * note.gain;
        }
    }
    QByteArray wav;
    QDataStream ds(&wav, QIODevice::WriteOnly);
    ds.setByteOrder(QDataStream::LittleEndian);
    const quint32 dataBytes = quint32(n * 2);
    ds.writeRawData("RIFF", 4); ds << quint32(36 + dataBytes); ds.writeRawData("WAVE", 4);
    ds.writeRawData("fmt ", 4); ds << quint32(16) << quint16(1) << quint16(1) << quint32(rate)
                                    << quint32(rate * 2) << quint16(2) << quint16(16);
    ds.writeRawData("data", 4); ds << dataBytes;
    for (double v : buf) ds << qint16(qBound(-1.0, v * 0.6, 1.0) * 32000);
    return wav;
}

QVector<Note> notesFor(const QString &name)
{
    if (name == "tick") return {{880, 0, 0.09, 0.6}};
    if (name == "go") return {{1318.5, 0, 0.25, 0.7}};
    if (name == "click") return {{1760, 0, 0.03, 0.3}};
    if (name == "rest") return {{659.3, 0, 0.18, 0.5}, {987.8, 0.12, 0.30, 0.6}};
    if (name == "trophy") return {{1046.5, 0, 0.5, 0.45}, {1318.5, 0.08, 0.5, 0.4}, {1568, 0.16, 0.7, 0.4}, {2093, 0.30, 0.8, 0.3}};
    if (name == "levelup")
        return {{523.3, 0, 0.18, 0.5}, {659.3, 0.12, 0.18, 0.5}, {784, 0.24, 0.18, 0.5}, {1046.5, 0.36, 0.7, 0.6},
                {1318.5, 0.36, 0.7, 0.35}};
    return {{440, 0, 0.1, 0.4}};
}

} // namespace

SoundService::SoundService(const QString &dataDir, QObject *parent)
    : QObject(parent), m_dir(dataDir + QStringLiteral("/sounds"))
{
}

bool SoundService::available()
{
#ifdef MOMENTUM_HAVE_MULTIMEDIA
    return true;
#else
    return false;
#endif
}

void SoundService::setVolume(double v)
{
    m_volume = qBound(0.0, v, 1.0);
#ifdef MOMENTUM_HAVE_MULTIMEDIA
    for (QSoundEffect *fx : std::as_const(m_fx)) fx->setVolume(float(m_volume));
#endif
}

QString SoundService::ensureFile(const QString &name)
{
    const QString user = QDir(m_dir).filePath(name + QStringLiteral(".wav"));
    if (QFile::exists(user)) return user;                                  // user override
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/sfx");
    QDir().mkpath(cache);
    const QString path = QDir(cache).filePath(name + QStringLiteral(".wav"));
    if (!QFile::exists(path)) {
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly)) return {};
        const QVector<Note> notes = notesFor(name);
        double total = 0;
        for (const Note &n : notes) total = qMax(total, n.start + n.dur);
        f.write(synth(notes, total + 0.05));
    }
    return path;
}

bool SoundService::voiceAvailable()
{
#ifdef MOMENTUM_HAVE_SPEECH
    return true;
#else
    return false;
#endif
}

void SoundService::setVoiceLocale(const QString &lang) { m_lang = lang; }

void SoundService::say(const QString &text)
{
    if (!m_enabled || !m_voice || text.isEmpty()) return;
#ifdef MOMENTUM_HAVE_SPEECH
    auto *tts = qobject_cast<QTextToSpeech *>(m_tts);
    if (!tts) {
        tts = new QTextToSpeech(this);
        m_tts = tts;
        connect(tts, &QTextToSpeech::stateChanged, this, [this](QTextToSpeech::State st) {
            if (st != QTextToSpeech::Speaking) platform::duckOtherAudio(false);
        });
    }
    if (!m_lang.isEmpty()) tts->setLocale(QLocale(m_lang));
    tts->setVolume(m_volume);
    tts->setRate(0.05);
    if (m_duck) platform::duckOtherAudio(true);
    tts->stop();
    tts->say(text);
#else
    Q_UNUSED(text);
#endif
}

void SoundService::play(const QString &name)
{
    if (!m_enabled) return;
#ifdef MOMENTUM_HAVE_MULTIMEDIA
    QSoundEffect *fx = m_fx.value(name);
    if (!fx) {
        const QString path = ensureFile(name);
        if (path.isEmpty()) return;                                        // gracefully skip
        fx = new QSoundEffect(this);
        fx->setSource(QUrl::fromLocalFile(path));
        fx->setVolume(float(m_volume));
        m_fx.insert(name, fx);
    }
    fx->play();
#else
    Q_UNUSED(name);
#endif
}

} // namespace mom
