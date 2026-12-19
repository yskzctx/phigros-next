package com.phigros.next;

import android.app.Activity;
import android.app.Application;
import android.content.Context;
import android.content.Intent;
import android.util.Log;
import android.view.KeyEvent;
import io.github.libxposed.api.XposedModule;
import java.lang.reflect.Method;

/** Modern libxposed (API 101) entry point for Phigros 4.1.0 (161) backend & in-game menu shell. */
public final class Entry extends XposedModule {
    private static final String TAG = "PhigrosNext";
    private static final String TARGET_PKG = "com.PigeonGames.Phigros";

    private volatile String processName;
    private volatile boolean hooksInstalled;

    @Override
    public void onModuleLoaded(ModuleLoadedParam param) {
        processName = param.getProcessName();
        try {
            ModuleAssets.init(getModuleApplicationInfo().sourceDir);
        } catch (Throwable t) {
            log(Log.WARN, TAG, "Failed to read module APK path", t);
        }
        try {
            Store.setRemotePreferences(getRemotePreferences(Store.PREFS_NAME));
        } catch (Throwable t) {
            log(Log.WARN, TAG, "RemotePreferences unavailable", t);
        }
    }

    @Override
    public void onPackageReady(PackageReadyParam param) {
        if (!param.isFirstPackage() || !TARGET_PKG.equals(param.getPackageName())) {
            return;
        }
        if (processName != null && !TARGET_PKG.equals(processName)) {
            return;
        }
        if (hooksInstalled) {
            return;
        }
        hooksInstalled = true;

        try {
            Method attach = Application.class.getDeclaredMethod("attach", Context.class);
            hook(attach).intercept(chain -> {
                Object result = chain.proceed();
                Host.attach((Context) chain.getArg(0), (Application) chain.getThisObject());
                return result;
            });

            Method dispatchKeyEvent = Activity.class.getDeclaredMethod("dispatchKeyEvent", KeyEvent.class);
            hook(dispatchKeyEvent).intercept(chain -> {
                Activity act = (Activity) chain.getThisObject();
                KeyEvent ev = (KeyEvent) chain.getArg(0);
                if (InGameMenuHost.onDispatchKeyEvent(act, ev)) {
                    return Boolean.TRUE;
                }
                return chain.proceed();
            });

            Method onNewIntent = Activity.class.getDeclaredMethod("onNewIntent", Intent.class);
            hook(onNewIntent).intercept(chain -> {
                Object result = chain.proceed();
                InGameMenuHost.onNewIntent((Activity) chain.getThisObject(), (Intent) chain.getArg(0));
                return result;
            });
        } catch (Throwable t) {
            hooksInstalled = false;
            log(Log.ERROR, TAG, "Failed to install modern libxposed hooks", t);
        }
    }
}
