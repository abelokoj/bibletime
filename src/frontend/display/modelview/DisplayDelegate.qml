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

import BibleTime 1.0
import QtQuick 2.2

Item {
    id: delegate
    property int spacing: 1.5 * BtQmlInterface.pixelsPerMM
    property int textWidth: listView.columns > 0 ? (listView.width / listView.columns) : listView.width
    property int vertSpace: Math.ceil(1 * BtQmlInterface.pixelsPerMM)
    property bool updating: false
    property int _columnsRevision: 0
    required property int index
    required property var model

    signal columnItemAdded(int column, Item item)

    function positionAt(x, y, column) {
        var columnViewItem = getColumnItem(column);
        if (!columnViewItem)
            return -1;
        return columnViewItem.positionAt(x - columnViewItem.x, y - columnViewItem.y);
    }

    function linkAt(x, y) {
        for (var i = columnRepeater.count - 1; i >= 0; --i) {
            var textItem = getColumnItem(i);
            if (textItem && x >= textItem.x)
                return textItem.linkAt(x - textItem.x, y - textItem.y);
        }
        var firstItem = getColumnItem(0);
        if (!firstItem)
            return "";
        return firstItem.linkAt(x - firstItem.x, y - firstItem.y);
    }

    function selectWordAt(x, y, column) {
        var columnViewItem = getColumnItem(column);
        if (!columnViewItem)
            return null;
        return columnViewItem.selectWordAt(x - columnViewItem.x, y - columnViewItem.y);
    }

    function dragStart(index, active) {
        if (active) {
            BtQmlInterface.dragHandler(index);
        }
    }

    function selectSingle(column, posFirst1, posLast1) {
        var item = getColumnItem(column);
        if (item)
            item.select(posFirst1, posLast1);
    }

    function selectFirst(column, posFirst1) {
        var item = getColumnItem(column);
        if (item)
            item.select(posFirst1, item.length);
    }

    function selectLast(column, posLast1) {
        var item = getColumnItem(column);
        if (item)
            item.select(0, posLast1);
    }

    function selectAll(column) {
        var item = getColumnItem(column);
        if (item)
            item.selectAll();
    }

    function deselect(column) {
        var item = getColumnItem(column);
        if (item)
            item.deselect();
    }

    function getDelegateHeight() {
        var _ = _columnsRevision;
        var h = listView.minRowHeight;
        var count = columnRepeater.count;
        for (var i = 0; i < count; ++i) {
            var item = columnRepeater.itemAt(i);
            if (item)
                h = Math.max(item.minHeight(), h);
        }
        return h + vertSpace;
    }

    function getColumnItem(column) {
        if (column < 0 || column >= columnRepeater.count)
            return null;
        return columnRepeater.itemAt(column);
    }

    width: listView.width
    height: getDelegateHeight()

    Repeater {
        id: columnRepeater
        model: Math.min(listView.columns, 10)

        delegate: ColumnItem {
            required property int index
            rowIndex: delegate.index
            column: index
            displayText: delegate.model ? (delegate.model["text" + column] ?? "") : ""
            displayTitle: delegate.model ? (delegate.model["title" + column] ?? "") : ""
            font: BtQmlInterface["font" + column]
            x: column * delegate.textWidth
            width: delegate.textWidth
            anchors.top: delegate.top
            anchors.bottom: delegate.bottom
            onHovered: function(link) { BtQmlInterface.setHoveredLink(link) }
        }
        onItemAdded: function(columnIndex, item) {
            ++delegate._columnsRevision;
            delegate.columnItemAdded(columnIndex, item);
        }
        onItemRemoved: function(columnIndex, item) {
            ++delegate._columnsRevision;
        }
    }
}
