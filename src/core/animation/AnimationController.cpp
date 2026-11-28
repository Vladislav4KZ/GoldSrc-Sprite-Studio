#include "AnimationController.h"

#include <algorithm>
#include <cmath>

namespace gss {

AnimationController::AnimationController(QObject* parent)
    : QObject(parent) {
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &AnimationController::onTick);
}

void AnimationController::setDocument(SpriteDocument* doc) {
    if (m_doc == doc) return;
    stop();
    m_doc = doc;
}

double AnimationController::totalDurationSeconds() const {
    if (!m_doc || m_doc->frameCount() <= 0) return 0.0;
    if (!m_useFrameIntervals) {
        return static_cast<double>(m_doc->frameCount()) / std::max(0.1, m_fps);
    }
    double total = 0.0;
    for (int i = 0; i < m_doc->frameCount(); ++i) {
        if (const SpriteSubFrame* sub = m_doc->sprite().displayFrameAt(i)) {
            total += std::max(0.01f, sub->interval);
        }
    }
    return total;
}

void AnimationController::play() {
    if (!m_doc || m_doc->frameCount() <= 1) return;
    if (!m_playing) {
        m_playing = true;
        emit playingChanged(true);
    }
    scheduleNextTick();
}

void AnimationController::pause() {
    if (m_playing) {
        m_timer.stop();
        m_playing = false;
        emit playingChanged(false);
    }
}

void AnimationController::togglePlayPause() {
    if (m_playing) pause();
    else play();
}

void AnimationController::stop() {
    m_timer.stop();
    if (m_playing) {
        m_playing = false;
        emit playingChanged(false);
    }
    if (m_doc && m_doc->frameCount() > 0) {
        m_doc->setCurrentFrameIndex(0);
    }
}

void AnimationController::nextFrame() {
    if (!m_doc || m_doc->frameCount() <= 0) return;
    const int next = (m_doc->currentFrameIndex() + 1) % m_doc->frameCount();
    m_doc->setCurrentFrameIndex(next);
}

void AnimationController::prevFrame() {
    if (!m_doc || m_doc->frameCount() <= 0) return;
    const int count = m_doc->frameCount();
    const int prev = (m_doc->currentFrameIndex() - 1 + count) % count;
    m_doc->setCurrentFrameIndex(prev);
}

void AnimationController::firstFrame() {
    if (!m_doc || m_doc->frameCount() <= 0) return;
    m_doc->setCurrentFrameIndex(0);
}

void AnimationController::lastFrame() {
    if (!m_doc || m_doc->frameCount() <= 0) return;
    m_doc->setCurrentFrameIndex(m_doc->frameCount() - 1);
}

void AnimationController::setLooping(bool loop) {
    if (m_looping != loop) {
        m_looping = loop;
        emit loopingChanged(m_looping);
    }
}

void AnimationController::setFps(double fps) {
    const double clamped = std::clamp(fps, 0.5, 120.0);
    if (!qFuzzyCompare(m_fps, clamped)) {
        m_fps = clamped;
        emit fpsChanged(m_fps);
        if (m_playing && !m_useFrameIntervals) {
            scheduleNextTick();
        }
    }
}

void AnimationController::setUseFrameIntervals(bool useIntervals) {
    if (m_useFrameIntervals != useIntervals) {
        m_useFrameIntervals = useIntervals;
        emit useFrameIntervalsChanged(m_useFrameIntervals);
        if (m_playing) {
            scheduleNextTick();
        }
    }
}

void AnimationController::onTick() {
    if (!m_playing || !m_doc || m_doc->frameCount() <= 1) {
        pause();
        return;
    }

    const int count = m_doc->frameCount();
    const int cur = m_doc->currentFrameIndex();
    if (cur + 1 >= count) {
        if (m_looping) {
            m_doc->setCurrentFrameIndex(0);
            scheduleNextTick();
        } else {
            pause();
        }
    } else {
        m_doc->setCurrentFrameIndex(cur + 1);
        scheduleNextTick();
    }
}

void AnimationController::scheduleNextTick() {
    if (!m_playing || !m_doc) return;
    int ms = static_cast<int>(std::lround(1000.0 / std::max(0.5, m_fps)));
    if (m_useFrameIntervals) {
        if (const SpriteSubFrame* sub = m_doc->currentFrame()) {
            ms = std::max(10, static_cast<int>(std::lround(sub->interval * 1000.0f)));
        }
    }
    m_timer.start(std::max(8, ms));
}

} // namespace gss
