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
import QtQuick 2.10

Rectangle {
    id: displayView

    // Mouse movement properties
    property bool mousePressedAndMoving: false
    property int mousePressedX: 0
    property int mousePressedY: 0
    property int mousePressedColumnIndex: -1
    property int mousePressedItemIndex: -1
    property int mousePressedTextPosition: -1
    property bool draggingInProgress: false
    property bool selectionInProgress: false
    property bool doubleClickSelected: false
    property string pressedLink: ""

    // Text selection properties
    property var selectionStart: null
    property var selectionEnd: null

    TextEdit {
        id: selectionTextExtractor
        visible: false
        readOnly: true
        enabled: false
    }

    function textIsHtml(dtext) {
        if (dtext.includes("<!DOCTYPE") || dtext.includes("<span"))
            return Text.RichText;
        return Text.PlainText;
    }

    function deselectCurrentSelection() {
        if (selectionStart === null || selectionEnd === null)
            return;
        let [start, end] = [selectionStart.itemIndex, selectionEnd.itemIndex];
        if (end < start)
            [start, end] = [end, start];
        do {
            const item = listView.itemAtIndex(start);
            if (item !== null) {
                /// \todo support multi-column selections:
                item.deselect(selectionStart.columnIndex);
            }
        } while (++start <= end);
    }

    function leftMousePress(x, y) {
        doubleClickSelected = false;
        mousePressedX = x;
        mousePressedY = y;
        mousePressedColumnIndex =
                (listView.columns > 0 && listView.width > 0)
                ? Math.floor(x / (listView.width / listView.columns))
                : -1;
        const cx = x + listView.contentX;
        const cy = y + listView.contentY;
        mousePressedItemIndex = listView.indexAt(cx, cy);
        if (mousePressedItemIndex < 0) {
            mousePressedTextPosition = -1;
            pressedLink = "";
        } else {
            const pressedItem = listView.itemAtIndex(mousePressedItemIndex);
            if (pressedItem === null) {
                mousePressedTextPosition = -1;
                pressedLink = "";
            } else {
                const rx = cx - pressedItem.x;
                const ry = cy - pressedItem.y;
                mousePressedTextPosition =
                        pressedItem.positionAt(rx, ry, mousePressedColumnIndex);
                pressedLink = pressedItem.linkAt(rx, ry);
            }
        }
    }

    function leftMouseDoubleClick(x, y) {
        if (listView.columns <= 0 || listView.width <= 0)
            return;
        const column = Math.floor(x / (listView.width / listView.columns));
        if (column < 0 || column >= listView.columns)
            return;
        const cx = x + listView.contentX;
        const cy = y + listView.contentY;
        const itemIndex = listView.indexAt(cx, cy);
        if (itemIndex < 0)
            return;
        const item = listView.itemAtIndex(itemIndex);
        if (item === null)
            return;
        const rx = cx - item.x;
        const ry = cy - item.y;
        if (isBibleReference(item.linkAt(rx, ry)))
            return;

        deselectCurrentSelection();
        selectionStart = null;
        selectionEnd = null;
        BtQmlInterface.clearSelection();

        const sel = item.selectWordAt(rx, ry, column);
        if (!sel || sel.text.length === 0)
            return;

        selectionStart = {
            columnIndex: column,
            itemIndex: itemIndex,
            textPosition: sel.start,
        };
        selectionEnd = {
            columnIndex: column,
            itemIndex: itemIndex,
            textPosition: sel.end,
        };
        doubleClickSelected = true;
        BtQmlInterface.setSelection(column, itemIndex, itemIndex, sel.text);
    }

    function leftMouseMove(x, y) {
        if (doubleClickSelected)
            return;
        // Do nothing unless mouse moved some distance from pressed location
        if (!mousePressedAndMoving) {
            const dragDistance = BtQmlInterface.startDragDistance;
            if ((Math.abs(mousePressedX - x) < dragDistance)
                && (Math.abs(mousePressedY - y) < dragDistance))
                return;
            mousePressedAndMoving = true;
        }

        /// \todo Handle cases of previous selections before left mouse press?

        // Handle dragging of cross references:
        if (draggingInProgress)
            return; // Prevent starting of selection and/or new drags:
        if (!selectionInProgress && isBibleReference(pressedLink)) {
            deselectCurrentSelection();
            selectionStart = null;
            selectionEnd = null;
            BtQmlInterface.clearSelection();

            draggingInProgress = true;
            BtQmlInterface.dragHandler(mousePressedItemIndex, pressedLink);
            return; // Prevent starting of selection
        }

        if (!selectionInProgress) {
            if (mousePressedTextPosition < 0) // Does not start selection
                return;
            deselectCurrentSelection(); /// \todo This can be optimized
            BtQmlInterface.clearSelection();
            selectionInProgress = true;
            selectionStart = {
                columnIndex: mousePressedColumnIndex,
                itemIndex: mousePressedItemIndex,
                textPosition: mousePressedTextPosition,
            };
        } else {
            deselectCurrentSelection(); /// \todo This can be optimized
        }

        const cx = x + listView.contentX;
        const cy = y + listView.contentY;
        const endItemIndex = listView.indexAt(cx, cy);
        if (endItemIndex < 0)
            return; // Don't change current selection

        const currentItem = listView.itemAtIndex(endItemIndex);
        if (currentItem === null)
            return;
        const rx = cx - currentItem.x;
        const ry = cy - currentItem.y;
        const endColumnIndex = selectionStart.columnIndex; /// \todo multi-col
        selectionEnd = {
            columnIndex: endColumnIndex,
            itemIndex: endItemIndex,
            textPosition: currentItem.positionAt(rx, ry, endColumnIndex),
        };

        // Apply selection
        let [start, end] = [selectionStart, selectionEnd];
        if (end.itemIndex < start.itemIndex) {
            [start, end] = [end, start];
        } else if (end.itemIndex == start.itemIndex) { // Single-row selection
            if (end.textPosition < start.textPosition)
                [start, end] = [end, start];
            currentItem.selectSingle(start.columnIndex,
                                     start.textPosition,
                                     end.textPosition);
            return;
        }
        {
            const startItem = listView.itemAtIndex(start.itemIndex);
            if (startItem !== null)
                startItem.selectFirst(start.columnIndex, start.textPosition);
        }
        for (let i = start.itemIndex + 1; i < end.itemIndex; ++i) {
            const item = listView.itemAtIndex(i);
            if (item !== null)
                item.selectAll(start.columnIndex);
        }
        {
            const endItem = listView.itemAtIndex(end.itemIndex);
            if (endItem !== null)
                endItem.selectLast(end.columnIndex, end.textPosition);
        }
    }

    // Since the itemAtIndex() function of the ListView will return null for
    // items which are not in view or cached, we can't use it to calculate the
    // whole of the selected text. Hence we reuse a hidden TextEdit widget
    // here to retrieve the selected texts without allocating per row.
    function selectedFromTextEdit(row, column, selectCallback) {
        const rawText = BtQmlInterface.rawText(row, column);
        try {
            selectionTextExtractor.textFormat = textIsHtml(rawText);
            selectionTextExtractor.text = rawText;
            selectCallback(selectionTextExtractor);
            return selectionTextExtractor.selectedText;
        } finally {
            selectionTextExtractor.deselect();
            selectionTextExtractor.text = "";
        }
    }

    function leftMouseRelease(x, y) {
        mousePressedAndMoving = false;
        if (doubleClickSelected) {
            doubleClickSelected = false;
            return;
        }
        if (draggingInProgress) {
            draggingInProgress = false;
            return;
        }

        if (selectionInProgress) { // Complete selection:
            selectionInProgress = false;

            let [start, end] = [selectionStart, selectionEnd];
            if (end.itemIndex < start.itemIndex) {
                [start, end] = [end, start];
            } else if (end.itemIndex == start.itemIndex) { // Single row
                if (end.textPosition < start.textPosition) {
                    [start, end] = [end, start];
                } else if (end.textPosition == start.textPosition) {
                    BtQmlInterface.clearSelection();
                    return;
                }
                BtQmlInterface.setSelection(
                        start.columnIndex,
                        start.itemIndex,
                        start.itemIndex,
                        selectedFromTextEdit(
                            start.itemIndex,
                            start.columnIndex,
                            (item) => item.select(start.textPosition,
                                                  end.textPosition)));
                return;
            }

            // Reconstruct selected text from multiple item indexes:
            const selectedTexts = [
                selectedFromTextEdit(
                        start.itemIndex,
                        start.columnIndex,
                        (item) => item.select(start.textPosition, item.length)),
            ];
            for (let i = start.itemIndex + 1; i < end.itemIndex; ++i)
                selectedTexts.push(
                        selectedFromTextEdit(
                            i, start.columnIndex, (item) => item.selectAll()));
            selectedTexts.push(
                    selectedFromTextEdit(
                        end.itemIndex,
                        start.columnIndex,
                        (item) => item.select(0, end.textPosition)));
            BtQmlInterface.setSelection(
                    start.columnIndex,
                    start.itemIndex,
                    end.itemIndex,
                    selectedTexts.join("\n"));
            return;
        }

        deselectCurrentSelection();
        selectionStart = null;
        selectionEnd = null;
        BtQmlInterface.clearSelection();

        if (openPersonalCommentary(mousePressedX, mousePressedY))
            return;
        if (isBibleReference(pressedLink))
            BtQmlInterface.setBibleKey(pressedLink);
    }

    function isBibleReference(url) {
        if (url === "" || url.includes("lemmamorph") || url.includes("footnote"))
            return false;
        return true;
    }

    function openPersonalCommentary(x, y) {
        var index = listView.indexAt( x,y + listView.contentY);
        var column = Math.floor(x / (listView.width / listView.columns));
        return listView.startEdit(index, column);
    }

    function updateReferenceText() {
        listView.updateReferenceText();
    }

    function scroll(value) {
        listView.scroll(value);
    }

    function isBlank(text) {
        return text.trim().length === 0;
    }

    function pageDown() {
        listView.scroll(listView.height * 0.8);
        updateReferenceText();
    }

    function pageUp() {
        listView.scroll(listView.height * -0.8);
        updateReferenceText();
    }

    function handlePositionItemOnScreen() {
        listView.positionViewAtIndex(index, ListView.Contain);
        updateReferenceText();
    }

    Component.onCompleted: {
        BtQmlInterface.positionItemOnScreen.connect(handlePositionItemOnScreen);
    }

    Connections {
        target: BtQmlInterface
        function onCurrentModelIndexChanged() {
            const index = BtQmlInterface.currentModelIndex;
            if (index >= 0)
                listView.positionViewAtIndex(index, ListView.Beginning);
        }
    }

    width: 10
    height: 10
    color: BtQmlInterface.backgroundColor

    FontMetrics {
        id: defaultFontMetrics
        font: BtQmlInterface.font0
    }

    ListView {
        id: listView

        readonly property int minRowHeight: {
            const scaled = Math.round(defaultFontMetrics.height * 1.5);
            return scaled > 30 ? scaled : 30;
        }
        property color textColor: BtQmlInterface.foregroundColor
        property color textBackgroundColor: BtQmlInterface.backgroundColor
        property int columns: BtQmlInterface.numModules
        property int savedRow: 0
        property int savedColumn: 0
        property int backgroundHighlightIndex: BtQmlInterface.backgroundHighlightColorIndex

        function scroll(value) {
            var y = contentY;
            contentY = y + value;
        }

        function startEdit(row, column) {
            if (!BtQmlInterface.moduleIsWritable(column))
                return false;
            if (BtQmlInterface.indexToVerse(row) === 0 )
                return false;
            savedRow = row;
            savedColumn = column;
            BtQmlInterface.openEditor(row, column);
            return true;
        }

        function finishEdit(newText) {
            BtQmlInterface.setRawText(savedRow, savedColumn, newText)
        }

        function updateReferenceText() {
            var index = indexAt(contentX, contentY + minRowHeight);
            if (index < 0)
                return;
            BtQmlInterface.changeReference(index);
        }

        clip: true
        anchors.fill: parent
        anchors.leftMargin: 0
        anchors.rightMargin: 0
        anchors.topMargin: 0
        anchors.bottomMargin: 0
        boundsMovement: Flickable.StopAtBounds
        focus: true
        maximumFlickVelocity: 900
        model: BtQmlInterface.textModel
        spacing: 2
        highlightFollowsCurrentItem: true
        currentIndex: BtQmlInterface.currentModelIndex
        onCurrentIndexChanged: {
            if (currentIndex >= 0)
                positionViewAtIndex(currentIndex, ListView.Beginning);
        }
        onMovementEnded: {
            updateReferenceText();
        }

        delegate: DisplayDelegate {
            // Due to the delegates being destroyed and re-created when the
            // ListView is scrolled or flicked, we need to re-apply any
            // selection to the newly recreated delegates.
            function restoreSelection(columnItem) {
                if (!columnItem || selectionStart === null || selectionEnd === null)
                    return;
                /// \todo support multi-column selections:
                if (selectionStart.columnIndex >= listView.columns)
                    return;
                let [start, end] = [selectionStart, selectionEnd];
                if (end.itemIndex < start.itemIndex) {
                    [start, end] = [end, start];
                } else if (end.itemIndex == start.itemIndex) {
                    if (end.textPosition < start.textPosition) {
                        [start, end] = [end, start];
                    } else if (end.textPosition == start.textPosition) {
                        return;
                    }
                    if (index == start.itemIndex)
                        columnItem.select(start.textPosition, end.textPosition);
                    return;
                }

                if ((index < start.itemIndex) || (index > end.itemIndex))
                    return;
                if (index == start.itemIndex) {
                    columnItem.select(start.textPosition, columnItem.length);
                } else if (index == end.itemIndex) {
                    columnItem.select(0, end.textPosition);
                } else {
                    columnItem.selectAll();
                }
            }

            Component.onCompleted: {
                if (selectionStart === null)
                    return;
                restoreSelection(getColumnItem(selectionStart.columnIndex));
            }

            onColumnItemAdded: function(column, item) {
                if (selectionStart !== null && column === selectionStart.columnIndex)
                    restoreSelection(item);
            }
        }
    }
}
