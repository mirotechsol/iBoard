/*
 * Copyright (C) 2015-2022 Département de l'Instruction Publique (DIP-SEM)
 *
 * Copyright (C) 2013 Open Education Foundation
 *
 * Copyright (C) 2010-2013 Groupement d'Intérêt Public pour
 * l'Education Numérique en Afrique (GIP ENA)
 *
 * This file is part of OpenBoard.
 *
 * OpenBoard is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, version 3 of the License,
 * with a specific linking exception for the OpenSSL project's
 * "OpenSSL" library (or with modified versions of it that use the
 * same license as the "OpenSSL" library).
 *
 * OpenBoard is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with OpenBoard. If not, see <http://www.gnu.org/licenses/>.
 */




#include <QtGui>
#include <QtSvg>

#include <QWebEngineView>

#include "UBGraphicsWidgetItemDelegate.h"
#include "UBGraphicsScene.h"

#include "core/UBApplication.h"
#include "gui/UBMainWindow.h"
#include "board/UBBoardController.h"
#include "board/UBBoardView.h"

#include "domain/UBGraphicsWidgetItem.h"
#include "domain/UBGraphicsDelegateFrame.h"

#include "core/UBSettings.h"

#include "core/memcheck.h"

UBGraphicsWidgetItemDelegate::UBGraphicsWidgetItemDelegate(UBGraphicsWidgetItem* pDelegated, int widgetType)
    : UBGraphicsItemDelegate(pDelegated, 0, GF_COMMON
                             | GF_RESPECT_RATIO | GF_SHOW_CONTENT_SOURCE)
    , freezeAction(nullptr)
    , setAsToolAction(nullptr)
    , mMaximizeButton(nullptr)
    , mMaximized(false)
    , mSavedLocked(false)
{
    mWidgetType = widgetType;
}


UBGraphicsWidgetItemDelegate::~UBGraphicsWidgetItemDelegate()
{
    // NOOP
}


void UBGraphicsWidgetItemDelegate::pin()
{
    UBApplication::boardController->moveGraphicsWidgetToControlView(delegated());
}

void UBGraphicsWidgetItemDelegate::createControls()
{
    UBGraphicsItemDelegate::createControls();

    if (delegated() && delegated()->resizable())
        frame()->setOperationMode(UBGraphicsDelegateFrame::Resizing);
}

void UBGraphicsWidgetItemDelegate::updateMenuActionState()
{
    UBGraphicsItemDelegate::updateMenuActionState();

    if (freezeAction)
        freezeAction->setChecked(delegated()->isFrozen());
}

void UBGraphicsWidgetItemDelegate::decorateMenu(QMenu* menu)
{
    UBGraphicsItemDelegate::decorateMenu(menu);

    freezeAction = menu->addAction(tr("Frozen"), this, SLOT(freeze(bool)));

    QIcon freezeIcon;
    freezeIcon.addPixmap(QPixmap(":/images/frozen.svg"), QIcon::Normal, QIcon::On);
    freezeIcon.addPixmap(QPixmap(":/images/unfrozen.svg"), QIcon::Normal, QIcon::Off);
    freezeAction->setIcon(freezeIcon);

    freezeAction->setCheckable(true);
    freezeAction->setEnabled(delegated()->freezable());

    if (delegated()->canBeTool())
    {
        setAsToolAction = mMenu->addAction(tr("Transform as Tool "), this, SLOT(pin()));
        QIcon pinIcon;
        pinIcon.addPixmap(QPixmap(":/images/unpin.svg"), QIcon::Normal, QIcon::On);
        pinIcon.addPixmap(QPixmap(":/images/pin.svg"), QIcon::Normal, QIcon::Off);
        setAsToolAction->setIcon(pinIcon);
    }
}


void UBGraphicsWidgetItemDelegate::freeze(bool frozen)
{
    if(frozen)
    {
       delegated()->freeze();
    }
    else
    {
       delegated()->unFreeze();
    }
}


UBGraphicsWidgetItem* UBGraphicsWidgetItemDelegate::delegated()
{
    return static_cast<UBGraphicsWidgetItem*>(mDelegated);
}


void UBGraphicsWidgetItemDelegate::remove(bool canundo)
{
    delegated()->closeInspector();
    delegated()->removeScript();
    UBGraphicsItemDelegate::remove(canundo);
}

void UBGraphicsWidgetItemDelegate::gotoContentSource()
{
    delegated()->inspectPage();
}


// ---------------------------------------------------------------------------
// iBoard: "full board" button - the widget fills the visible board area
// (inside the toolbars) and is locked until it is restored.

void UBGraphicsWidgetItemDelegate::buildButtons()
{
    UBGraphicsItemDelegate::buildButtons();

    if (!mMaximizeButton && frame())
    {
        mMaximizeButton = new DelegateButton(mMaximized ? ":/images/restoreWidget.svg" : ":/images/maximizeWidget.svg",
                                             mDelegated, frame(), Qt::TopLeftSection);
        mMaximizeButton->setToolTip(mMaximized ? tr("Restore size") : tr("Fill the board"));
        connect(mMaximizeButton, SIGNAL(clicked()), this, SLOT(toggleMaximize()));
        mButtons << mMaximizeButton;
    }
}

void UBGraphicsWidgetItemDelegate::freeButtons()
{
    // the button is a child of the frame and is deleted with it
    mMaximizeButton = nullptr;
    UBGraphicsItemDelegate::freeButtons();
}

void UBGraphicsWidgetItemDelegate::toggleMaximize()
{
    UBGraphicsWidgetItem* item = delegated();
    UBBoardView* view = UBApplication::boardController ? UBApplication::boardController->controlView() : nullptr;

    if (!item || !view)
        return;

    if (!mMaximized)
    {
        mSavedPos = item->pos();
        mSavedTransform = item->transform();
        mSavedSize = item->size();
        mSavedLocked = isLocked();

        // keep room for the selection frame and its buttons
        const int margin = UBSettings::objectFrameWidth + 8;
        QRect viewRect = view->viewport()->rect().adjusted(margin, margin, -margin, -margin);
        QRectF sceneRect = view->mapToScene(viewRect).boundingRect();

        if (sceneRect.width() < 50 || sceneRect.height() < 50)
            return;

        item->setTransform(QTransform());
        item->setPos(sceneRect.topLeft());
        item->resize(sceneRect.size());
        setLocked(true);
        mMaximized = true;
    }
    else
    {
        item->resize(mSavedSize);
        item->setTransform(mSavedTransform);
        item->setPos(mSavedPos);
        setLocked(mSavedLocked);
        mMaximized = false;
    }

    if (mMaximizeButton)
    {
        mMaximizeButton->setFileName(mMaximized ? ":/images/restoreWidget.svg" : ":/images/maximizeWidget.svg");
        mMaximizeButton->setToolTip(mMaximized ? tr("Restore size") : tr("Fill the board"));
    }

    updateMenuActionState();
    positionHandles();
}
