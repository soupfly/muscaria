/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef KIS_TOUCH_SHELL_H
#define KIS_TOUCH_SHELL_H

#include <QObject>
#include <QPointer>

#include "kritaui_export.h"

class KisMainWindow;
class QAbstractButton;
class QWidget;
template<typename T> class QList;

/**
 * Muscaria's touch shell: a phone-sized main screen laid over Krita's canvas.
 *
 * A bar of buttons at the bottom (brush or eraser, tool, brush, colour, full
 * screen, layers, back), size and opacity sliders above it and a row of round
 * buttons at the top (undo, redo, view, selection). Everything drives Krita's
 * own actions and canvas resources. While the shell is active the window stays
 * in canvas-only mode; "Advanced mode" turns the shell off and brings back
 * Krita's desktop window.
 */
class KRITAUI_EXPORT KisTouchShell : public QObject
{
    Q_OBJECT
public:
    explicit KisTouchShell(KisMainWindow *mainWindow);
    ~KisTouchShell() override;

    /// The shell of the (only, on Android) main window, or null.
    static KisTouchShell *instance();

    bool isActive() const;
    void setActive(bool active);

    /// Hide or show the shell's bars, leaving only the canvas.
    void toggleFullScreen();

    /// Android's Back: closes what is open, or opens the back menu.
    void handleBack();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void refresh();
    void layoutWidgets();
    bool isTabletLayout() const;
    void showBanner(const QString &text, int ms);
    void checkMemory();
    void installBackHandler();
    void hideAll();
    QList<QWidget *> canvasWidgets() const;
    void updateToolIcons();
    void feedSmartShape(QObject *watched, QEvent *event); // 9h
    void showPanel(QWidget *content, const QString &title, QAbstractButton *from);
    void hidePanel();
    void setDesktopUiHidden(bool hidden);
    void newCanvas(int width = 0, int height = 0);
    void save();
    void saveAndClose();
    void share();
    void addRuler(const QString &assistantId);
    void setRulerSnap(bool on);

    struct Private;
    Private *const d;
};

#endif
