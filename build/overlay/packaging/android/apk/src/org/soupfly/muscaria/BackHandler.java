/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
package org.soupfly.muscaria;

import android.app.Activity;
import android.os.Build;
import android.window.OnBackInvokedCallback;
import android.window.OnBackInvokedDispatcher;

import org.qtproject.qt5.android.QtNative;

/**
 * Android 13 and later deliver the Back gesture to OnBackInvokedCallback instead of as a
 * key, so Qt never sees it and Android closes the app. This sends it to the touch shell
 * (KisTouchShell::handleBack) instead. Older versions still get the Back key in Qt.
 */
public class BackHandler {

    private static native void nativeBack();

    private static Object sCallback;

    public BackHandler() {
    }

    /** Called from C++ once the shell is ready. */
    public static void install() {
        final Activity activity = QtNative.activity();
        if (activity == null || Build.VERSION.SDK_INT < 33) {
            return;
        }
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (sCallback != null) {
                    return;
                }
                OnBackInvokedCallback callback = new OnBackInvokedCallback() {
                    @Override
                    public void onBackInvoked() {
                        nativeBack();
                    }
                };
                activity.getOnBackInvokedDispatcher()
                    .registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT, callback);
                sCallback = callback;
            }
        });
    }

    /** Back in the gallery: leave as Android would, but keep the app ready. */
    public static void leave() {
        final Activity activity = QtNative.activity();
        if (activity == null) {
            return;
        }
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                activity.moveTaskToBack(true);
            }
        });
    }
}
