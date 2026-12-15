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
    id: columnView

    required property int rowIndex
    required property int column
    required property string displayText
    required property string displayTitle
    required property font font
    visible: columnView.column < listView.columns
    property alias length: columnText.length
    property color textColor: BtQmlInterface.foregroundColor
    property color textBackgroundColor: BtQmlInterface.backgroundColor
    property color textBackgroundHighlightColor: BtQmlInterface.backgroundHighlightColor

    signal hovered(string link);
    signal setSelection(bool selected, int selectFirstIndex, int selectLastIndex, int posFirst, int posLast)

    function minHeight() {
        var h = columnText.height + (isBlank(columnView.displayTitle) ? 0 : columnTitle.height);
        return h;
    }

    function select(posFirst, posLast) {
        columnText.select(posFirst, posLast);
    }

    function deselect() {
        columnText.deselect();
    }

    function selectAll() {
        columnText.selectAll();
    }

    function selectWordAt(x, y) {
        var textRelativeX = x - columnText.x;
        var textRelativeY = y - columnText.y;
        if (textRelativeY < 0 || textRelativeY > columnText.height
                || columnText.length === 0)
            return null;
        var pos = columnText.positionAt(textRelativeX, textRelativeY);
        if (pos < 0)
            return null;
        columnText.cursorPosition = pos;
        columnText.selectWord();
        if (columnText.selectionStart === columnText.selectionEnd
                || columnText.selectedText.length === 0) {
            columnText.deselect();
            return null;
        }
        return {
            start: columnText.selectionStart,
            end: columnText.selectionEnd,
            text: columnText.selectedText,
        };
    }

    function linkAt(x, y) {
        var textRelativeX = x - columnText.x;
        var textRelativeY = y - columnText.y;
        var url = columnText.linkAt(textRelativeX, textRelativeY);
        return url;
    }

    function positionAt(x, y) {
        var xColumnTextItem = columnText.x;
        var yColumnTextItem = columnText.y;
        return columnText.positionAt(x - xColumnTextItem,y - yColumnTextItem);
    }

    function isBlank(text) {
        return text.trim().length === 0;
    }

    Rectangle {
        id: r0

        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        color: (listView.backgroundHighlightIndex === columnView.rowIndex)? textBackgroundHighlightColor: textBackgroundColor
        border.width: (BtQmlInterface.moduleIsWritable(columnView.column))? 1 : 0
        border.color: "gray"
    }

    Text {
        id: columnTitle

        anchors.top: parent.top
        anchors.left: parent.left
        color: columnView.textColor
        font: columnView.font
        text: columnView.displayTitle
        textFormat: Text.RichText
        visible: columnView.displayTitle != ""
        width: columnView.width
        wrapMode: Text.WordWrap
    }

    TextEdit {
        id: columnText

        anchors.top: columnTitle.visible ? columnTitle.bottom : parent.top
        anchors.left: columnView.left
        color: columnView.textColor
        font: columnView.font
        readOnly: true
        text: {
            if (!columnView.visible)
                return "";
            var isHtml = displayView.textIsHtml(columnView.displayText);
            textFormat = isHtml;
            return columnView.displayText;
        }
        visible: columnView.visible
        width: columnView.width
        wrapMode: Text.WordWrap
        onLinkHovered: function(link) { columnView.hovered(link) }
    }
}
