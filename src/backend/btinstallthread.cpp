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

#include "btinstallthread.h"

#include <memory>
#include <QByteArray>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <Qt>
#include <utility>
#include <vector>
#include "../util/btconnect.h"
#include "btinstallbackend.h"
#include "btinstallmgr.h"

// Sword includes:
#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wextra-semi"
#pragma GCC diagnostic ignored "-Wsuggest-override"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
#endif
#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wsuggest-destructor-override"
#endif
#include <installmgr.h>
#include <swbuf.h>
#include <swmgr.h>
#ifdef __clang__
#pragma clang diagnostic pop
#endif
#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif


namespace {

inline bool runMkdir(QDir & dir, QString const & dirName) {
    if (!dir.exists(dirName)) {
        if (!dir.mkpath(dirName)) {
            qDebug() << "failed to make directory" << dirName;
            return false;
        }
        qDebug() << "made directory" << dirName;
    }
    return true;
}

bool ensureSwordTree(QString const & rootPath) {
    QDir dir(rootPath);
    return runMkdir(dir, rootPath)
           && runMkdir(dir, QStringLiteral("modules"))
           && runMkdir(dir, QStringLiteral("mods.d"));
}

std::unique_ptr<QTemporaryDir> makeTempSwordDir(QString const & targetDir,
                                                QString const & prefix)
{
    auto tryCreate = [](QString const & baseDir, QString const & pfx) {
        auto dir = std::make_unique<QTemporaryDir>(
                QDir(baseDir).filePath(pfx + QStringLiteral("-XXXXXX")));
        if (dir->isValid() && ensureSwordTree(dir->path()))
            return dir;
        return std::unique_ptr<QTemporaryDir>{};
    };

    QString const cleanTarget = QDir::cleanPath(targetDir);
    QString const parentPath = QFileInfo(cleanTarget).path();
    if (!parentPath.isEmpty() && parentPath != cleanTarget) {
        if (auto dir = tryCreate(parentPath, prefix))
            return dir;
    }
    if (auto dir = tryCreate(cleanTarget, prefix))
        return dir;

    auto fallback = std::make_unique<QTemporaryDir>();
    if (fallback->isValid() && ensureSwordTree(fallback->path()))
        return fallback;
    return {};
}

QByteArray findSwordModuleName(sword::SWMgr & mgr, QString const & moduleName) {
    QByteArray const exact = moduleName.toUtf8();
    if (mgr.getModules().find(exact.constData()) != mgr.getModules().end())
        return exact;
    for (auto const & entry : mgr.getModules()) {
        QString const candidate = QString::fromUtf8(entry.first.c_str());
        if (candidate.compare(moduleName, Qt::CaseInsensitive) == 0)
            return QByteArray(entry.first.c_str());
    }
    return {};
}

QString normalizePrefixPath(QString const & path) {
    if (path.isEmpty())
        return {};
    QString const canonical = QFileInfo(path).canonicalFilePath();
    if (!canonical.isEmpty())
        return QDir::cleanPath(canonical);
    return QDir::cleanPath(QDir(path).absolutePath());
}

void appendUniquePrefix(QStringList & prefixes, QString const & rawPath) {
    QString const normalized = normalizePrefixPath(rawPath);
    if (normalized.isEmpty())
        return;
    QFileInfo const candidateInfo(normalized);
    for (QString const & existing : prefixes) {
        if (existing == normalized || QFileInfo(existing) == candidateInfo)
            return;
    }
    prefixes.append(normalized);
}

} // anonymous namespace

void BtInstallThread::run() {
    // Make sure target/mods.d and target/modules exist:
    int const numJobs = static_cast<int>(m_jobs.size());
    if (!ensureSwordTree(m_destination)) {
        for (int i = 0; i < numJobs; ++i)
            Q_EMIT installCompleted(i, false);
        return;
    }

    for (int i = 0; i < numJobs; ++i) {
        if (m_stopRequested.load(std::memory_order_acquire)) {
            Q_EMIT installCompleted(i, false);
            break;
        }
        installModule(i, m_jobs.at(i));
        if (m_stopRequested.load(std::memory_order_acquire))
            break;
    }
}

void BtInstallThread::installModule(int const moduleIndex,
                                    InstallJob const & job)
{
    Q_EMIT preparingInstall(moduleIndex);

    sword::InstallSource installSource =
            BtInstallBackend::source(job.installSourceName);
    QByteArray const moduleNameUtf8 = job.moduleName.toUtf8();

    // Step 1: Stage download/copy into a sibling temporary directory so any
    // cancellation or download failure leaves an existing module untouched.
    auto stagingDir = makeTempSwordDir(m_destination,
                                       QStringLiteral(".bt-staging"));
    if (!stagingDir) {
        qWarning() << "Failed to create staging directory for module:"
                   << job.moduleName;
        Q_EMIT installCompleted(moduleIndex, false);
        return;
    }

    QByteArray const stagingPathEncoded = QFile::encodeName(stagingDir->path());
    int stageStatus = -1;
    {
        BtInstallMgr downloadMgr(nullptr, &m_stopRequested);
        BT_CONNECT(&downloadMgr, &BtInstallMgr::percentCompleted,
                   this,
                   [this, moduleIndex](int const totalProgress, int const) {
                       Q_EMIT statusUpdated(moduleIndex, totalProgress);
                   },
                   Qt::DirectConnection);
        BT_CONNECT(&downloadMgr, &BtInstallMgr::downloadStarted,
                   this,
                   [this, moduleIndex] {
                       Q_EMIT downloadStarted(moduleIndex);
                   },
                   Qt::DirectConnection);

        sword::SWMgr stagingMgr(stagingPathEncoded.constData(),
                                true, nullptr, false, false);
        if (BtInstallBackend::isRemote(installSource)) {
            stageStatus = downloadMgr.installModule(&stagingMgr,
                                                    nullptr,
                                                    moduleNameUtf8.constData(),
                                                    &installSource);
        } else {
            stageStatus = downloadMgr.installModule(&stagingMgr,
                                                    installSource.directory.c_str(),
                                                    moduleNameUtf8.constData());
        }
    }

    if (stageStatus != 0 || m_stopRequested.load(std::memory_order_acquire)) {
        if (stageStatus != 0 && stageStatus != -1
            && !m_stopRequested.load(std::memory_order_acquire))
        {
            qWarning() << "Error with install:" << stageStatus
                       << "module:" << job.moduleName;
        }
        Q_EMIT installCompleted(moduleIndex, false);
        return;
    }

    QByteArray stagedName;
    {
        sword::SWMgr stagedVerifyMgr(stagingPathEncoded.constData(),
                                     true, nullptr, false, false);
        stagedName = findSwordModuleName(stagedVerifyMgr, job.moduleName);
    }
    if (stagedName.isEmpty()) {
        if (QDir(stagingDir->path() + QStringLiteral("/mods.d"))
                .entryList(QDir::Files).isEmpty())
        {
            qWarning() << "Staged install produced no module files for:"
                       << job.moduleName;
            Q_EMIT installCompleted(moduleIndex, false);
            return;
        }
        stagedName = moduleNameUtf8;
    }

    // Step 2: Only after staging succeeds, back up and remove any existing
    // installed copies across known prefixes.
    QStringList candidatePrefixes;
    appendUniquePrefix(candidatePrefixes, job.existingPrefixPath);
    appendUniquePrefix(candidatePrefixes, m_destination);

    struct BackupEntry {
        QString prefixPath;
        QByteArray swordModuleName;
        std::unique_ptr<QTemporaryDir> backupDir;
    };
    std::vector<BackupEntry> backups;

    BtInstallMgr commitMgr;
    auto restoreBackups = [&backups, &commitMgr]() {
        for (auto const & entry : backups) {
            if (!entry.backupDir || !entry.backupDir->isValid())
                continue;
            if (!ensureSwordTree(entry.prefixPath))
                continue;
            QByteArray const prefixEncoded = QFile::encodeName(entry.prefixPath);
            QByteArray const backupEncoded =
                    QFile::encodeName(entry.backupDir->path());
            sword::SWMgr restoreMgr(prefixEncoded.constData(),
                                    true, nullptr, false, false);
            int const restoreStatus =
                    commitMgr.installModule(&restoreMgr,
                                            backupEncoded.constData(),
                                            entry.swordModuleName.constData());
            if (restoreStatus != 0) {
                qWarning() << "Failed to restore backup for module:"
                           << entry.swordModuleName << "to" << entry.prefixPath
                           << "status:" << restoreStatus;
            }
        }
    };

    bool backupAndRemoveOk = true;
    for (QString const & prefix : candidatePrefixes) {
        QByteArray const prefixEncoded = QFile::encodeName(prefix);
        sword::SWMgr oldMgr(prefixEncoded.constData(),
                            true, nullptr, false, false);
        QByteArray const existingName = findSwordModuleName(oldMgr, job.moduleName);
        if (existingName.isEmpty())
            continue;

        auto backupDir = makeTempSwordDir(prefix, QStringLiteral(".bt-backup"));
        if (!backupDir) {
            qWarning() << "Failed to create backup directory for module:"
                       << job.moduleName << "at" << prefix;
            backupAndRemoveOk = false;
            break;
        }

        QByteArray const backupEncoded = QFile::encodeName(backupDir->path());
        sword::SWMgr backupMgr(backupEncoded.constData(),
                               true, nullptr, false, false);
        int const backupStatus =
                commitMgr.installModule(&backupMgr,
                                        prefixEncoded.constData(),
                                        existingName.constData());
        if (backupStatus != 0) {
            qWarning() << "Failed to back up existing module:"
                       << job.moduleName << "from" << prefix
                       << "status:" << backupStatus;
            backupAndRemoveOk = false;
            break;
        }

        qDebug() << "Removing module" << job.moduleName << "from" << prefix;
        int const removeStatus =
                commitMgr.removeModule(&oldMgr, existingName.constData());
        backups.push_back(BackupEntry{prefix, existingName, std::move(backupDir)});
        if (removeStatus != 0) {
            qWarning() << "Failed to remove existing module:"
                       << job.moduleName << "from" << prefix
                       << "status:" << removeStatus;
            backupAndRemoveOk = false;
            break;
        }
    }

    if (!backupAndRemoveOk) {
        restoreBackups();
        Q_EMIT installCompleted(moduleIndex, false);
        return;
    }

    // Step 3: Commit from staging directory into the final destination,
    // restoring backups on error.
    QByteArray const destPathEncoded = QFile::encodeName(m_destination);
    sword::SWMgr destMgr(destPathEncoded.constData(),
                         true, nullptr, false, false);
    int const commitStatus =
            commitMgr.installModule(&destMgr,
                                    stagingPathEncoded.constData(),
                                    stagedName.constData());
    if (commitStatus != 0) {
        qWarning() << "Failed to commit staged module:" << job.moduleName
                   << "status:" << commitStatus;
        {
            sword::SWMgr partialDestMgr(destPathEncoded.constData(),
                                        true, nullptr, false, false);
            QByteArray const partialName =
                    findSwordModuleName(partialDestMgr, job.moduleName);
            if (!partialName.isEmpty())
                commitMgr.removeModule(&partialDestMgr, partialName.constData());
        }
        restoreBackups();
        Q_EMIT installCompleted(moduleIndex, false);
        return;
    }

    Q_EMIT statusUpdated(moduleIndex, 100);
    Q_EMIT installCompleted(moduleIndex, true);
}
