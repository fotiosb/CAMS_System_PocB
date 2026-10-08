#pragma once

#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QtConcurrent/QtConcurrentRun>

#include <exception>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>

namespace datacenter {

// The result of background work: a value, or the message of the exception it threw.
template <class T>
struct Outcome {
    std::optional<T> value;
    std::string error;
};

// Runs core service calls on the Qt thread pool and hands each outcome back on the GUI thread.
// While any task runs the window is busy.
class TaskRunner : public QObject {
    Q_OBJECT

public:
    explicit TaskRunner(QObject* parent = nullptr) : QObject(parent) {}

    bool busy() const { return running_ > 0; }

    // `work` runs on a worker thread; `done(Outcome<T>)` runs on the GUI thread afterwards.
    template <class Work, class Done>
    void run(const QString& activity, Work work, Done done)
    {
        using T = std::invoke_result_t<Work&>;
        begin(activity);
        auto* watcher = new QFutureWatcher<Outcome<T>>(this);
        connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, done = std::move(done)]() mutable {
            Outcome<T> outcome = watcher->result();
            watcher->deleteLater();
            end();
            done(std::move(outcome));
        });
        watcher->setFuture(QtConcurrent::run([work = std::move(work)]() mutable -> Outcome<T> {
            try {
                return {std::optional<T>(work()), {}};
            } catch (const std::exception& e) {
                return {std::nullopt, e.what()};
            } catch (...) {
                return {std::nullopt, "unexpected error"};
            }
        }));
    }

    // Shows `text` as the current activity. Callable from any thread.
    void reportProgress(const QString& text);

signals:
    void busyChanged(bool busy);
    void activityChanged(const QString& text);

private:
    void begin(const QString& activity);
    void end();

    int running_ = 0;
};

} // namespace datacenter
