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

#include "ctextrendering.h"

#include <utility>


namespace Rendering {

/** HTML rendering for the text display widgets.
 * @short Rendering for the html display widget.
 * @author The BibleTime team
 */

class CDisplayRendering : public CTextRendering {

public: // methods:

    static QString keyToHTMLAnchor(QString const& key);

    explicit CDisplayRendering(bool forQtRichText = true);
    CDisplayRendering(DisplayOptions const & displayOptions,
                      FilterOptions const & filterOptions,
                      bool forQtRichText = true);

    QString const & displayTemplateName() const noexcept
    { return m_displayTemplateName; }

    void setDisplayTemplateName(QString displayTemplateName) noexcept
    { m_displayTemplateName = std::move(displayTemplateName); }

    double fontScale() const noexcept { return m_fontScale; }

    void setFontScale(double const fontScale) noexcept
    { m_fontScale = fontScale; }

    QString renderDisplayEntry(
            BtConstModuleList const & modules,
            QString const & key,
            CTextRendering::KeyTreeItem::Settings::KeyRenderingFace
                    keyRendering =
                        CTextRendering::KeyTreeItem::Settings::CompleteShort,
            CSwordModuleInfo const * baseModule = nullptr,
            QString const & chapterTitle = {})
            const;

protected: // methods:

    QString entryLink(KeyTreeItem const & item,
                      CSwordModuleInfo const & module) const override;

    QString finishText(QString const & text,
                       KeyTree const & tree,
                       QString const & chapterTitle)
            const override;

private: // Fields:

    QString m_displayTemplateName;
    double m_fontScale = 1.0;

}; /* class CDisplayRendering */

} /* namespace Rendering */
