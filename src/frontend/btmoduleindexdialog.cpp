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

#include "btmoduleindexdialog.h"

#include <exception>
#include <QCloseEvent>
#include <QMetaObject>
#include <QPushButton>
#include <QThread>
#include <Qt>
#include <utility>
#include "../backend/drivers/cswordmoduleinfo.h"
#include "../util/btassert.h"
#include "../util/btconnect.h"
#include "messagedialog.h"


bool BtModuleIndexDialog::indexAllModules(QList<CSwordModuleInfo *> const & modules) {
    if (modules.empty())
        return true;

    BtModuleIndexDialog d(static_cast<int>(modules.size()));
    return d.indexAllModulesPrivate(modules);
}

BtModuleIndexDialog::BtModuleIndexDialog(int const numModules)
    : QProgressDialog(tr("Preparing to index modules..."),
                      QString(),
                      0,
                      numModules * 100,
                      nullptr)
    , m_cancelButton(new QPushButton(tr("Cancel"), this))
{
    setWindowTitle(tr("Creating indices"));
    setWindowModality(Qt::ApplicationModal);
    setAutoClose(false);
    setAutoReset(false);
    setMinimumDuration(0);
    setCancelButton(m_cancelButton);
    disconnect(m_cancelButton, &QPushButton::clicked,
               this, &QProgressDialog::cancel);
    BT_CONNECT(m_cancelButton, &QPushButton::clicked,
               this, &BtModuleIndexDialog::requestCancel);
}

BtModuleIndexDialog::~BtModuleIndexDialog() noexcept {
    if (m_workerThread) {
        m_cancelRequested.store(true, std::memory_order_release);
        if (m_workerThread->isRunning())
            m_workerThread->wait();
    }
}

void BtModuleIndexDialog::closeEvent(QCloseEvent * const event) {
    if (!m_finished) {
        requestCancel();
        event->ignore();
        return;
    }
    QProgressDialog::closeEvent(event);
}

void BtModuleIndexDialog::reject() {
    if (!m_finished) {
        requestCancel();
        return;
    }
    QProgressDialog::reject();
}

void BtModuleIndexDialog::requestCancel() {
    if (m_finished)
        return;
    m_cancelRequested.store(true, std::memory_order_release);
    setLabelText(tr("Canceling indexing..."));
    if (m_cancelButton)
        m_cancelButton->setEnabled(false);
}

bool BtModuleIndexDialog::indexAllModulesPrivate(
        QList<CSwordModuleInfo *> const & modules)
{
    QList<CSwordModuleInfo::IndexBuildParams> jobs;
    jobs.reserve(modules.size());
    for (auto * const m : modules) {
        BT_ASSERT(!m->hasIndex());
        jobs.append(m->prepareIndexBuild());
    }

    m_workerThread.reset(QThread::create([this, jobs = std::move(jobs)] {
        bool success = true;
        bool unknownException = false;
        QString errorMessage;

        int const numJobs = static_cast<int>(jobs.size());
        for (int moduleIndex = 0; moduleIndex < numJobs; ++moduleIndex) {
            if (m_cancelRequested.load(std::memory_order_acquire)) {
                success = false;
                break;
            }

            auto const & job = jobs.at(moduleIndex);
            QMetaObject::invokeMethod(
                    this,
                    [this, name = job.moduleName] {
                        if (!m_finished
                            && !m_cancelRequested.load(std::memory_order_acquire))
                        {
                            setLabelText(tr("Creating index for work: %1").arg(name));
                        }
                    },
                    Qt::QueuedConnection);

            auto const onProgress = [this, moduleIndex](int const percentage) {
                int const clamped =
                        percentage < 0 ? 0 : (percentage > 100 ? 100 : percentage);
                int const totalValue = moduleIndex * 100 + clamped;
                QMetaObject::invokeMethod(
                        this,
                        [this, totalValue] {
                            if (!m_finished
                                && !m_cancelRequested.load(std::memory_order_acquire))
                            {
                                setValue(totalValue);
                            }
                        },
                        Qt::QueuedConnection);
            };

            try {
                bool const built = CSwordModuleInfo::buildIndexForParams(
                        job, m_cancelRequested, onProgress);
                if (!built || m_cancelRequested.load(std::memory_order_acquire)) {
                    success = false;
                    break;
                }
            } catch (std::exception const & e) {
                errorMessage = QString::fromUtf8(e.what());
                success = false;
                break;
            } catch (...) {
                unknownException = true;
                success = false;
                break;
            }

            int const completedValue = (moduleIndex + 1) * 100;
            QMetaObject::invokeMethod(
                    this,
                    [this, completedValue] {
                        if (!m_finished
                            && !m_cancelRequested.load(std::memory_order_acquire))
                        {
                            setValue(completedValue);
                        }
                    },
                    Qt::QueuedConnection);
        }

        QMetaObject::invokeMethod(
                this,
                [this, success, unknownException, errorMessage = std::move(errorMessage)] {
                    m_succeeded = success
                                  && !m_cancelRequested.load(std::memory_order_acquire);
                    m_errorMessage = unknownException
                                     ? tr("<UNKNOWN EXCEPTION>")
                                     : errorMessage;
                    m_finished = true;
                    if (m_succeeded) {
                        accept();
                    } else {
                        QProgressDialog::reject();
                    }
                },
                Qt::QueuedConnection);
    }));

    m_workerThread->start();
    if (!m_finished)
        exec();

    if (m_workerThread) {
        m_workerThread->wait();
        m_workerThread.reset();
    }

    if (!m_errorMessage.isEmpty()) {
        message::showWarning(parentWidget(),
                             tr("Indexing aborted"),
                             tr("An internal error occurred while building "
                                "the index:<br/><br/>%1")
                                 .arg(m_errorMessage.toHtmlEscaped()));
    }

    if (!m_succeeded) {
        // Delete already created indices:
        for (auto * const m : modules)
            if (m->hasIndex())
                m->deleteIndex();
        return false;
    }

    for (auto * const m : modules)
        m->notifyIndexBuilt();
    return true;
}
