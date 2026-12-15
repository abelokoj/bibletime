/*********
*
* In the name of the Father, and of the Son, and of the Holy Spirit.
*
* This file is part of BibleTime's source code, https://bibletime.info/
*
* Copyright 1999-2026 by the BibleTime developers.
* The BibleTime source code is licensed under the GNU General Public License
* version 2.0.
*
**********/

#pragma once

#include <QThread>

#include <atomic>
#include <QList>
#include <QObject>
#include <QString>
#include <utility>


class BtInstallThread: public QThread {

        Q_OBJECT

    public: // types:

        struct InstallJob {
            QString moduleName;
            QString installSourceName;
            QString existingPrefixPath;
        };

    public: // methods:

        BtInstallThread(QList<InstallJob> jobs,
                        QString destination,
                        QObject * const parent = nullptr)
            : QThread(parent)
            , m_jobs(std::move(jobs))
            , m_destination(std::move(destination))
            , m_stopRequested(false)
        {}

        void stopInstall() noexcept
        { m_stopRequested.store(true, std::memory_order_release); }

    Q_SIGNALS:

        /** Emitted when starting the installation. */
        void preparingInstall(int moduleIndex);

        /** Emitted when the first file download has been started. */
        void downloadStarted(int moduleIndex);

        /** Emitted when the install progress status is updated. */
        void statusUpdated(int moduleIndex, int progressPercent);

        /** Emitted when installing is complete. */
        void installCompleted(int moduleIndex, bool success);

    protected: // methods:

        void run() override;

    private: // methods:

        void installModule(int moduleIndex, InstallJob const & job);

    private: // fields:

        QList<InstallJob> const m_jobs;
        QString const m_destination;
        std::atomic<bool> m_stopRequested;

};
