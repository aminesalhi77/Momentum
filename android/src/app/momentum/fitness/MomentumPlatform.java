// Phone integration called from C++ (src/services/platform.cpp) through JNI.
package app.momentum.fitness;

import android.app.Activity;
import android.app.AlarmManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.net.Uri;
import android.view.accessibility.AccessibilityManager;

import java.io.File;
import android.os.Build;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;
import android.view.WindowManager;

import java.text.SimpleDateFormat;
import java.util.Calendar;
import java.util.Date;
import java.util.Locale;

public class MomentumPlatform {
    static final String PREFS = "momentum_reminder";

    public static void vibrate(Context ctx, int ms) {
        try {
            Vibrator v;
            if (Build.VERSION.SDK_INT >= 31) {
                VibratorManager vm = (VibratorManager) ctx.getSystemService(Context.VIBRATOR_MANAGER_SERVICE);
                v = vm.getDefaultVibrator();
            } else {
                v = (Vibrator) ctx.getSystemService(Context.VIBRATOR_SERVICE);
            }
            if (v != null && v.hasVibrator())
                v.vibrate(VibrationEffect.createOneShot(Math.max(5, ms), VibrationEffect.DEFAULT_AMPLITUDE));
        } catch (Exception ignored) { }
    }

    public static void keepScreenOn(Context ctx, final boolean on) {
        if (!(ctx instanceof Activity)) return;
        final Activity a = (Activity) ctx;
        a.runOnUiThread(() -> {
            if (on) a.getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            else a.getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        });
    }

    public static void requestNotificationPermission(Context ctx) {
        if (Build.VERSION.SDK_INT < 33 || !(ctx instanceof Activity)) return;
        final String perm = "android.permission.POST_NOTIFICATIONS";
        if (ctx.checkSelfPermission(perm) != PackageManager.PERMISSION_GRANTED)
            ((Activity) ctx).requestPermissions(new String[] { perm }, 4711);
    }

    public static void scheduleReminder(Context ctx, boolean enabled, int hour, int minute, String title, String text) {
        SharedPreferences p = ctx.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
        p.edit().putString("title", title).putString("text", text).apply();
        AlarmManager am = (AlarmManager) ctx.getSystemService(Context.ALARM_SERVICE);
        Intent i = new Intent(ctx, ReminderReceiver.class);
        PendingIntent pi = PendingIntent.getBroadcast(ctx, 1, i,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
        am.cancel(pi);
        if (!enabled) return;
        Calendar c = Calendar.getInstance();
        c.set(Calendar.HOUR_OF_DAY, hour);
        c.set(Calendar.MINUTE, minute);
        c.set(Calendar.SECOND, 0);
        if (c.getTimeInMillis() <= System.currentTimeMillis()) c.add(Calendar.DAY_OF_YEAR, 1);
        // inexact: no exact-alarm permission needed, the OS batches it within a few minutes
        am.setInexactRepeating(AlarmManager.RTC_WAKEUP, c.getTimeInMillis(), AlarmManager.INTERVAL_DAY, pi);
    }

    // ---- share sheet: files live in cache/share and are served by MomentumFileProvider
    public static void shareFile(Context ctx, String path, String mime, String title) {
        try {
            File src = new File(path);
            File dir = new File(ctx.getCacheDir(), "share");
            dir.mkdirs();
            File f = new File(dir, src.getName());
            if (!src.getCanonicalPath().equals(f.getCanonicalPath())) {   // provider serves cache/share only
                java.nio.file.Files.copy(src.toPath(), f.toPath(), java.nio.file.StandardCopyOption.REPLACE_EXISTING);
            }
            Uri uri = Uri.parse("content://" + ctx.getPackageName() + ".files/" + Uri.encode(f.getName()));
            Intent send = new Intent(Intent.ACTION_SEND);
            send.setType(mime);
            send.putExtra(Intent.EXTRA_STREAM, uri);
            send.putExtra(Intent.EXTRA_SUBJECT, title);
            if (mime.startsWith("text/")) send.putExtra(Intent.EXTRA_TEXT, title);
            send.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            Intent chooser = Intent.createChooser(send, title);
            chooser.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            if (!(ctx instanceof Activity)) chooser.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            ctx.startActivity(chooser);
        } catch (Exception ignored) { }
    }

    // ---- coach voice / cues: lower other apps' music briefly instead of pausing it
    static AudioFocusRequest focus;

    public static void duckOtherAudio(Context ctx, boolean on) {
        try {
            AudioManager am = (AudioManager) ctx.getSystemService(Context.AUDIO_SERVICE);
            if (am == null) return;
            if (on) {
                if (focus == null) {
                    focus = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN_TRANSIENT_MAY_DUCK)
                            .setAudioAttributes(new AudioAttributes.Builder()
                                    .setUsage(AudioAttributes.USAGE_ASSISTANCE_SONIFICATION)
                                    .setContentType(AudioAttributes.CONTENT_TYPE_SPEECH).build())
                            .build();
                }
                am.requestAudioFocus(focus);
            } else if (focus != null) {
                am.abandonAudioFocusRequest(focus);
            }
        } catch (Exception ignored) { }
    }

    public static float fontScale(Context ctx) {
        return ctx.getResources().getConfiguration().fontScale;
    }

    public static boolean screenReaderOn(Context ctx) {
        AccessibilityManager am = (AccessibilityManager) ctx.getSystemService(Context.ACCESSIBILITY_SERVICE);
        return am != null && am.isEnabled() && am.isTouchExplorationEnabled();
    }

    // ---- home-screen widget
    public static void updateWidget(Context ctx, int streak, String title, String sub, boolean trained) {
        ctx.getSharedPreferences(MomentumWidget.PREFS, Context.MODE_PRIVATE).edit()
                .putInt("streak", streak).putString("title", title).putString("sub", sub).putBoolean("trained", trained).apply();
        try { MomentumWidget.refreshAll(ctx); } catch (Exception ignored) { }
    }

    public static void markTrainedToday(Context ctx) {
        ctx.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().putString("lastTrained", today()).apply();
    }

    static String today() {
        return new SimpleDateFormat("yyyy-MM-dd", Locale.US).format(new Date());
    }
}
