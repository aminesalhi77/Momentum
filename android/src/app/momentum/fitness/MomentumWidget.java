// Home-screen widget: streak flame + today's workout; tapping it opens Momentum.
// The app writes the text through MomentumPlatform.updateWidget() whenever the snapshot changes.
package app.momentum.fitness;

import android.app.PendingIntent;
import android.appwidget.AppWidgetManager;
import android.appwidget.AppWidgetProvider;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.widget.RemoteViews;

public class MomentumWidget extends AppWidgetProvider {
    static final String PREFS = "momentum_widget";

    @Override
    public void onUpdate(Context ctx, AppWidgetManager mgr, int[] ids) {
        for (int id : ids) mgr.updateAppWidget(id, build(ctx));
    }

    static int res(Context ctx, String name, String type) {
        return ctx.getResources().getIdentifier(name, type, ctx.getPackageName());
    }

    static RemoteViews build(Context ctx) {
        SharedPreferences p = ctx.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
        RemoteViews v = new RemoteViews(ctx.getPackageName(), res(ctx, "momentum_widget", "layout"));
        int streak = p.getInt("streak", 0);
        boolean trained = p.getBoolean("trained", false);
        v.setTextViewText(res(ctx, "widget_streak", "id"), String.valueOf(streak));
        v.setTextViewText(res(ctx, "widget_title", "id"), p.getString("title", "Momentum"));
        v.setTextViewText(res(ctx, "widget_sub", "id"), p.getString("sub", trained ? "Trained today" : "Tap to start"));
        Intent launch = ctx.getPackageManager().getLaunchIntentForPackage(ctx.getPackageName());
        if (launch != null) {
            PendingIntent pi = PendingIntent.getActivity(ctx, 7, launch, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
            v.setOnClickPendingIntent(res(ctx, "widget_root", "id"), pi);
        }
        return v;
    }

    static void refreshAll(Context ctx) {
        AppWidgetManager mgr = AppWidgetManager.getInstance(ctx);
        int[] ids = mgr.getAppWidgetIds(new ComponentName(ctx, MomentumWidget.class));
        for (int id : ids) mgr.updateAppWidget(id, build(ctx));
    }
}
