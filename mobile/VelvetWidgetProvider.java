package xyz.velvetstudio.link;

import android.app.PendingIntent;
import android.appwidget.AppWidgetManager;
import android.appwidget.AppWidgetProvider;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.widget.RemoteViews;
import org.json.JSONArray;
import org.json.JSONObject;
import java.text.NumberFormat;
import java.util.Locale;

public class VelvetWidgetProvider extends AppWidgetProvider {
    public static final String PREFS = "velvet_widget";
    public static final String KEY_SNAPSHOT = "snapshot";

    public static void refreshAll(Context context) {
        AppWidgetManager mgr = AppWidgetManager.getInstance(context);
        int[] ids = mgr.getAppWidgetIds(new ComponentName(context, VelvetWidgetProvider.class));
        if (ids != null && ids.length > 0) {
            for (int id : ids) updateOne(context, mgr, id);
        }
    }

    @Override
    public void onUpdate(Context context, AppWidgetManager mgr, int[] ids) {
        for (int id : ids) updateOne(context, mgr, id);
    }

    private static void updateOne(Context context, AppWidgetManager mgr, int widgetId) {
        SharedPreferences prefs = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
        String raw = prefs.getString(KEY_SNAPSHOT, null);

        String model = "Velvet Link";
        int today = 0;
        int leftPct = 50;
        int rightPct = 50;
        String updated = "打开 App 同步";
        int[] week = new int[7];
        String[] days = {"一", "二", "三", "四", "五", "六", "日"};

        if (raw != null) {
            try {
                JSONObject o = new JSONObject(raw);
                model = o.optString("model", model);
                today = o.optInt("today", 0);
                leftPct = Math.max(0, Math.min(100, o.optInt("leftPct", 50)));
                rightPct = Math.max(0, Math.min(100, o.optInt("rightPct", 50)));
                updated = o.optString("updated", updated);
                JSONArray w = o.optJSONArray("week");
                if (w != null && w.length() == 7) {
                    for (int i = 0; i < 7; i++) week[i] = Math.max(0, w.optInt(i, 0));
                }
                JSONArray d = o.optJSONArray("days");
                if (d != null && d.length() == 7) {
                    for (int i = 0; i < 7; i++) days[i] = d.optString(i, days[i]);
                }
            } catch (Exception ignored) {
            }
        }

        RemoteViews views = new RemoteViews(context.getPackageName(), R.layout.velvet_widget);
        views.setTextViewText(R.id.w_model, model);
        views.setTextViewText(R.id.w_updated, updated);
        views.setTextViewText(R.id.w_today, NumberFormat.getNumberInstance(Locale.US).format(today));
        views.setTextViewText(R.id.w_lr, "左手 " + leftPct + "% · 右手 " + rightPct + "%");
        views.setImageViewBitmap(R.id.w_chart, renderChart(week, days, leftPct));

        Intent intent = new Intent(context, MainActivity.class);
        intent.setFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TOP);
        PendingIntent pi = PendingIntent.getActivity(
            context, 0, intent, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
        views.setOnClickPendingIntent(R.id.w_root, pi);
        mgr.updateAppWidget(widgetId, views);
    }

    private static Bitmap renderChart(int[] week, String[] days, int leftPct) {
        final int W = 480, H = 148;
        Bitmap bmp = Bitmap.createBitmap(W, H, Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(bmp);
        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);

        int max = 1;
        for (int v : week) if (v > max) max = v;

        float slotW = W / 7f;
        float barW = slotW * 0.48f;
        float chartTop = 8f, chartBottom = 92f;
        float chartH = chartBottom - chartTop;

        Paint textPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        textPaint.setColor(0xFF8C8B84);
        textPaint.setTextSize(20f);
        textPaint.setTextAlign(Paint.Align.CENTER);

        for (int i = 0; i < 7; i++) {
            float cx = slotW * i + slotW / 2f;
            float ratio = week[i] > 0 ? Math.max(0.10f, week[i] / (float) max) : 0.06f;
            float bh = chartH * ratio;
            float top = chartBottom - bh;
            p.setColor(week[i] == 0 ? 0xFFE6E4DD : (i == 6 ? 0xFFFC602A : 0xFFF7B59C));
            c.drawRoundRect(new RectF(cx - barW / 2f, top, cx + barW / 2f, chartBottom), 8f, 8f, p);
            c.drawText(days[i], cx, chartBottom + 24f, textPaint);
        }

        /* Left / Right balance bar */
        float barTop = 132f, barBot = 144f;
        float splitX = W * (leftPct / 100f);
        p.setColor(0xFF252620);
        c.drawRoundRect(new RectF(0f, barTop, W, barBot), 6f, 6f, p);
        if (leftPct > 0) {
            p.setColor(0xFFFC602A);
            c.drawRoundRect(new RectF(0f, barTop, Math.max(12f, splitX), barBot), 6f, 6f, p);
        }
        return bmp;
    }
}
