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

#include "btquickwidget.h"
#include "../../bibletime.h"

#include <algorithm>
#include <QCursor>
#include <QGuiApplication>
#include <QMimeData>
#include <QMouseEvent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QResizeEvent>
#include <Qt>
#include <QWheelEvent>
#include "../../../backend/drivers/cswordmoduleinfo.h"
#include "../../../backend/managers/cswordbackend.h"
#include "../../../util/btassert.h"
#include "../../BtMimeData.h"
#include "btqmlinterface.h"


BtQuickWidget::BtQuickWidget(QWidget * const parent)
    : QQuickWidget(parent)
    , m_qmlInterface(
        engine()->singletonInstance<BtQmlInterface *>(BtQmlInterface::typeId))
{
    BT_ASSERT(m_qmlInterface);
    m_qmlInterface->setScreen(screen());

    setAcceptDrops(true);

    engine()->addImportPath(QStringLiteral("qrc:/qt/qml"));
    setSource(QUrl(QStringLiteral("qrc:/qt/qml/DisplayView.qml")));

    m_scrollTimer.setInterval(100);
    m_scrollTimer.setSingleShot(false);
    connect(&m_scrollTimer, &QTimer::timeout, this,
            [this]{
                int const y = mapFromGlobal(QCursor::pos()).y();
                if ((y >= 0) && (y < height()))
                    return;
                int dist;
                if (y < 0) {
                    scroll(-8);
                    dist = -y;
                } else {
                    scroll(8);
                    dist = y - height() + 1;
                }
                int const clampedDist = std::min(dist, 10);
                m_scrollTimer.setInterval(500 / (clampedDist * clampedDist));
            });

    m_resizeTimer.setInterval(50);
    m_resizeTimer.setSingleShot(true);
    connect(&m_resizeTimer, &QTimer::timeout, this,
            [this]{ m_qmlInterface->setDisplayWidth(width()); });
}

void BtQuickWidget::dragEnterEvent(QDragEnterEvent * const e) {
    if (auto const * const btmimedata =
                qobject_cast<BTMimeData const *>(e->mimeData()))
    {
        auto const & item = btmimedata->bookmarks().first();
        auto * const m =
                CSwordBackend::instance().findModuleByName(item.module());
        BT_ASSERT(m);

        // Is bible reference bookmark compatible with the module type?
        CSwordModuleInfo::ModuleType bookmarkType = m->type();
        if ((bookmarkType == CSwordModuleInfo::Bible
             || bookmarkType == CSwordModuleInfo::Commentary)
            && m_qmlInterface->isBibleOrCommentary())
        {
            e->acceptProposedAction();
        } else {
            QQuickWidget::dragEnterEvent(e);
        }
    }
}

void BtQuickWidget::dropEvent(QDropEvent * const e) {
    if (auto const * const btmimedata =
                qobject_cast<BTMimeData const *>(e->mimeData()))
    {
        BookmarkItem item = btmimedata->bookmarks().first();
        Q_EMIT referenceDropped(item.key());
        e->acceptProposedAction();
        return;
    }
}

// Reimplementation from QQuickWidget
void BtQuickWidget::dragMoveEvent( QDragMoveEvent* e ) {
    if (e->mimeData()->hasFormat(QStringLiteral("BibleTime/Bookmark"))) {
        e->acceptProposedAction();
        return;
    }
    //don't accept the action!
    e->ignore();
}

void BtQuickWidget::updateReferenceText() { callQml("updateReferenceText"); }

void BtQuickWidget::pageDown() { callQml("pageDown"); }

void BtQuickWidget::pageUp() { callQml("pageUp"); }

CSwordKey* BtQuickWidget::getMouseClickedKey() {
    return m_qmlInterface->getMouseClickedKey();
}

void BtQuickWidget::scroll(int const pixels) { callQml("scroll", pixels); }

// Catch Leave event here insteaded of leaveEvent(e), because
// QMdiSubwindow does not pass leaveEvent on down.
bool BtQuickWidget::event(QEvent* e) {
    if (e->type() == QEvent::Leave) {
        m_qmlInterface->cancelMagTimer();
    } else if (e->type() == QEvent::ScreenChangeInternal
               || e->type() == QEvent::Show)
    {
        m_qmlInterface->setScreen(screen());
    }
    return QQuickWidget::event(e);
}

void BtQuickWidget::mouseDoubleClickEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        auto const position = event->position().toPoint();
        callQml("leftMouseDoubleClick", position.x(), position.y());
        event->accept();
        return;
    }
    QQuickWidget::mouseDoubleClickEvent(event);
}

void BtQuickWidget::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        auto const position = event->position().toPoint();
        callQml("leftMousePress", position.x(), position.y());
        event->accept();
        return;
    }
    QQuickWidget::mousePressEvent(event);
}

void BtQuickWidget::mouseMoveEvent(QMouseEvent *event) {
    if ((event->buttons() & Qt::LeftButton) == Qt::LeftButton) {
        auto const position = event->position().toPoint();
        auto const y = position.y();
        if (y < 0 || y > height()) {
            if (!m_scrollTimer.isActive())
                m_scrollTimer.start();
        } else {
            m_scrollTimer.stop();
        }

        callQml("leftMouseMove", position.x(), y);
        event->accept();
        return;
    }
    return QQuickWidget::mouseMoveEvent(event);
}

void BtQuickWidget::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        m_scrollTimer.stop();
        auto const position = event->position().toPoint();
        callQml("leftMouseRelease", position.x(), position.y());
        event->accept();
        return;
    }
    return QQuickWidget::mouseReleaseEvent(event);
}

void BtQuickWidget::resizeEvent(QResizeEvent * const event) {
    QQuickWidget::resizeEvent(event);
    if (event->oldSize().width() <= 0) {
        m_qmlInterface->setDisplayWidth(event->size().width());
    } else {
        m_resizeTimer.start();
    }
}

void BtQuickWidget::wheelEvent(QWheelEvent * event) {
    BibleTime::instance()->autoScrollStop();
    if (event->modifiers() & Qt::ControlModifier) {
        int delta = event->angleDelta().y();
        if (delta == 0)
            delta = event->pixelDelta().y();
        if (delta != 0) {
            constexpr int stepDelta = 120;
            m_wheelZoomRemainder += delta;
            while (m_wheelZoomRemainder >= stepDelta) {
                m_qmlInterface->zoomIn();
                m_wheelZoomRemainder -= stepDelta;
            }
            while (m_wheelZoomRemainder <= -stepDelta) {
                m_qmlInterface->zoomOut();
                m_wheelZoomRemainder += stepDelta;
            }
        }
        event->accept();
        return;
    }
    m_wheelZoomRemainder = 0;
    QQuickWidget::wheelEvent(event);
}
