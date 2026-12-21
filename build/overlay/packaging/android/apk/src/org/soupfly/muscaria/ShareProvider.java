/*
 *  SPDX-FileCopyrightText: 2026 Muscaria contributors
 *
 *  SPDX-License-Identifier: GPL-3.0-or-later
 */
package org.soupfly.muscaria;

import android.app.Activity;
import android.content.ClipData;
import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Intent;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileNotFoundException;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

import org.qtproject.qt5.android.QtNative;

/**
 * Hands a picture to other apps through Android's share sheet. The picture is copied into
 * the app's cache ("share" folder) and offered read-only as
 * content://<package>.share/<name>, so no storage permission is needed.
 */
public class ShareProvider extends ContentProvider {

    private static File shareDir(android.content.Context context) {
        File dir = new File(context.getCacheDir(), "share");
        dir.mkdirs();
        return dir;
    }

    private File fileFor(Uri uri) throws FileNotFoundException {
        String name = uri.getLastPathSegment();
        if (name == null || name.contains("/") || name.startsWith(".")) {
            throw new FileNotFoundException("Bad name");
        }
        File file = new File(shareDir(getContext()), name);
        if (!file.isFile()) {
            throw new FileNotFoundException(name);
        }
        return file;
    }

    @Override
    public boolean onCreate() {
        return true;
    }

    @Override
    public Cursor query(Uri uri, String[] projection, String selection, String[] selectionArgs, String sortOrder) {
        File file;
        try {
            file = fileFor(uri);
        } catch (FileNotFoundException e) {
            return null;
        }
        MatrixCursor cursor = new MatrixCursor(new String[] {OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE});
        cursor.addRow(new Object[] {file.getName(), file.length()});
        return cursor;
    }

    @Override
    public String getType(Uri uri) {
        return typeFor(uri.getLastPathSegment());
    }

    // Brush files (.bundle, .kpp) go out as plain files, so any app can keep them.
    private static String typeFor(String name) {
        if (name == null) return "image/png";
        if (name.endsWith(".jpg") || name.endsWith(".jpeg")) return "image/jpeg";
        if (name.endsWith(".bundle") || name.endsWith(".kpp")) return "application/octet-stream";
        if (name.endsWith(".psd")) return "image/vnd.adobe.photoshop";
        if (name.endsWith(".zip")) return "application/zip";
        return "image/png";
    }

    @Override
    public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException {
        return ParcelFileDescriptor.open(fileFor(uri), ParcelFileDescriptor.MODE_READ_ONLY);
    }

    @Override
    public Uri insert(Uri uri, ContentValues values) {
        return null;
    }

    @Override
    public int delete(Uri uri, String selection, String[] selectionArgs) {
        return 0;
    }

    @Override
    public int update(Uri uri, ContentValues values, String selection, String[] selectionArgs) {
        return 0;
    }

    /** Called from C++: offer the picture at @p path to other apps under @p name. */
    public static void share(final String path, final String name, final String title) {
        final Activity activity = QtNative.activity();
        if (activity == null) return;
        try {
            File dir = shareDir(activity);
            File[] old = dir.listFiles();
            if (old != null) {
                for (File f : old) f.delete(); // only the latest shared picture is kept
            }
            File target = new File(dir, name);
            try (InputStream in = new FileInputStream(path); OutputStream out = new FileOutputStream(target)) {
                byte[] buffer = new byte[65536];
                int n;
                while ((n = in.read(buffer)) > 0) out.write(buffer, 0, n);
            }
            new File(path).delete();

            final Uri uri = Uri.parse("content://" + activity.getPackageName() + ".share/" + Uri.encode(name));
            final Intent send = new Intent(Intent.ACTION_SEND);
            send.setType(typeFor(name));
            send.putExtra(Intent.EXTRA_STREAM, uri);
            send.setClipData(ClipData.newRawUri(name, uri));
            send.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            activity.runOnUiThread(new Runnable() {
                @Override
                public void run() {
                    activity.startActivity(Intent.createChooser(send, title));
                }
            });
        } catch (Exception e) {
            android.util.Log.e("Muscaria", "Sharing failed", e);
        }
    }
}
