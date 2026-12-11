#pragma once

#include <QHash>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QScreen>

#include <functional>

// Freezes the screen: asks KWin (org.kde.KWin.ScreenShot2) for an image of every
// monitor at once, in its native resolution. KWin writes the raw pixels into a
// pipe; each pipe is drained on a worker thread, so all monitors arrive in
// parallel and the GUI thread never blocks.
class Grabber : public QObject
{
    Q_OBJECT
public:
    using Images = QHash<QScreen *, QImage>;
    using Callback = std::function<void(const Images &)>;

    explicit Grabber(QObject *parent = nullptr);

    // Calls done() on the GUI thread once every screen is captured. Screens that
    // failed are left out (so an empty map means nothing could be captured).
    void grab(bool includeCursor, Callback done);

private:
    struct Job;
    void finishOne(const std::shared_ptr<Job> &job);
};
