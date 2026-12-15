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

#include "btcolorwidget.h"

#include <algorithm>
#include <QColorDialog>
#include <QEvent>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPalette>
#include <QSizePolicy>
#include <Qt>


BtColorWidget::BtColorWidget(QWidget * parent)
        : QFrame(parent)
{
    setFrameShadow(QFrame::Sunken);
    setFrameShape(QFrame::StyledPanel);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setAutoFillBackground(true);
    setBackgroundRole(QPalette::Window);
}

QSize BtColorWidget::sizeHint() const {
    auto const h = std::max(18, fontMetrics().height() + 4);
    return QSize(std::max(35, h * 2), h);
}

void BtColorWidget::setColor(QColor const & color) {
    QPalette p(palette());
    p.setColor(QPalette::Normal, QPalette::Window, color);
    setPalette(p);
    update();
}

void BtColorWidget::changeEvent(QEvent * event) {
    QFrame::changeEvent(event);
    if (event->type() == QEvent::FontChange
        || event->type() == QEvent::StyleChange)
    {
        updateGeometry();
    }
}

void BtColorWidget::mouseReleaseEvent(QMouseEvent * event) {
    if (event->button() == Qt::LeftButton) {
        event->accept();
        QColor const color(QColorDialog::getColor(
            palette().color(QPalette::Normal, QPalette::Window),
            this));
        if (color.isValid()) {
            setColor(color);
            Q_EMIT changed(color);
        }
    }
}
