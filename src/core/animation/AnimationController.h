#pragma once

#include "../document/SpriteDocument.h"

#include <QObject>
#include <QPointer>
#include <QTimer>

namespace gss {

class AnimationController : public QObject {
    Q_OBJECT
public:
    explicit AnimationController(QObject* parent = nullptr);

    void setDocument(SpriteDocument* doc);
    SpriteDocument* document() const { return m_doc; }

    bool isPlaying() const { return m_playing; }
    bool isLooping() const { return m_looping; }
    double fps() const { return m_fps; }
    bool useFrameIntervals() const { return m_useFrameIntervals; }

    double totalDurationSeconds() const;

public slots:
    void play();
    void pause();
    void togglePlayPause();
    void stop();
    void nextFrame();
    void prevFrame();
    void firstFrame();
    void lastFrame();
    void setLooping(bool loop);
    void setFps(double fps);
    void setUseFrameIntervals(bool useIntervals);

signals:
    void playingChanged(bool playing);
    void loopingChanged(bool looping);
    void fpsChanged(double fps);
    void useFrameIntervalsChanged(bool enabled);

private slots:
    void onTick();

private:
    void scheduleNextTick();

    QPointer<SpriteDocument> m_doc;
    QTimer m_timer;
    bool m_playing = false;
    bool m_looping = true;
    double m_fps = 10.0;
    bool m_useFrameIntervals = false;
};

} // namespace gss
