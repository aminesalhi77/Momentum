// Daily reminder fired by AlarmManager; stays quiet when a workout was already logged today.
package app.momentum.fitness;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.os.Build;

public class ReminderReceiver extends BroadcastReceiver {
    static final String CHANNEL = "momentum_reminders";

    @Override
    public void onReceive(Context ctx, Intent intent) {
        SharedPreferences p = ctx.getSharedPreferences(MomentumPlatform.PREFS, Context.MODE_PRIVATE);
        if (MomentumPlatform.today().equals(p.getString("lastTrained", ""))) return;
        NotificationManager nm = (NotificationManager) ctx.getSystemService(Context.NOTIFICATION_SERVICE);
        if (Build.VERSION.SDK_INT >= 26 && nm.getNotificationChannel(CHANNEL) == null) {
            NotificationChannel ch = new NotificationChannel(CHANNEL, "Training reminders",
                    NotificationManager.IMPORTANCE_DEFAULT);
            ch.setDescription("A daily nudge when you haven't trained yet");
            nm.createNotificationChannel(ch);
        }
        Intent launch = ctx.getPackageManager().getLaunchIntentForPackage(ctx.getPackageName());
        PendingIntent open = PendingIntent.getActivity(ctx, 0, launch,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
        Notification.Builder b = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(ctx, CHANNEL)
                                                             : new Notification.Builder(ctx);
        b.setSmallIcon(ctx.getResources().getIdentifier("ic_stat_momentum", "drawable", ctx.getPackageName()))
         .setContentTitle(p.getString("title", "Time to train"))
         .setContentText(p.getString("text", "A quick session keeps your streak alive."))
         .setColor(0xFFF0303F)
         .setAutoCancel(true)
         .setContentIntent(open);
        nm.notify(1, b.build());
    }
}
