package com.phigros.next;

import android.app.Application;
import android.content.Context;
import android.content.SharedPreferences;
import io.github.libxposed.service.XposedService;
import io.github.libxposed.service.XposedServiceHelper;
import java.util.Map;

/**
 * Module app Application entry point binding modern libxposed service (API 101+)
 * to synchronize configuration via RemotePreferences instead of deprecated MODE_WORLD_READABLE.
 */
public final class ModuleApp extends Application implements XposedServiceHelper.OnServiceListener {
    private static volatile XposedService xposedService;

    @Override
    public void onCreate() {
        super.onCreate();
        XposedServiceHelper.registerListener(this);
    }

    @Override
    public void onServiceBind(XposedService service) {
        xposedService = service;
        try {
            SharedPreferences remote = service.getRemotePreferences(Store.PREFS_NAME);
            migrateLocalIfEmpty(this, remote);
            Store.setRemotePreferences(remote);
        } catch (Throwable ignored) {
            Store.setRemotePreferences(null);
        }
    }

    @Override
    public void onServiceDied(XposedService service) {
        if (xposedService == service) {
            xposedService = null;
            Store.setRemotePreferences(null);
        }
    }

    public static XposedService service() {
        return xposedService;
    }

    private static void migrateLocalIfEmpty(Context ctx, SharedPreferences remote) {
        if (ctx == null || remote == null) return;
        try {
            Map<String, ?> existing = remote.getAll();
            if (existing != null && !existing.isEmpty()) return;
            SharedPreferences local = ctx.getSharedPreferences(Store.PREFS_NAME, Context.MODE_PRIVATE);
            Map<String, ?> localAll = local.getAll();
            if (localAll == null || localAll.isEmpty()) return;
            SharedPreferences.Editor ed = remote.edit();
            for (Map.Entry<String, ?> entry : localAll.entrySet()) {
                String k = entry.getKey();
                Object v = entry.getValue();
                if (v instanceof Boolean) ed.putBoolean(k, (Boolean) v);
                else if (v instanceof Integer) ed.putInt(k, (Integer) v);
                else if (v instanceof Long) ed.putLong(k, (Long) v);
                else if (v instanceof Float) ed.putFloat(k, (Float) v);
                else if (v instanceof String) ed.putString(k, (String) v);
            }
            ed.commit();
        } catch (Throwable ignored) {}
    }
}
