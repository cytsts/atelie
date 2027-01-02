// SPDX-License-Identifier: MIT
// O pouco que só se faz em Java. O nome da classe e o do pacote são os que o The Forge procura: motor/forge/Common_3/Application/Config.h.
package com.forge.unittest;

import android.app.AlertDialog;
import android.app.NativeActivity;
import android.content.pm.PackageManager;
import android.view.Display;
import android.view.Surface;
import android.view.View;

public class ForgeBaseActivity extends NativeActivity {
    static { System.loadLibrary("atelie"); }                // a NativeActivity também a abre, mas não para os métodos daqui

    private static native void nativeOnAlertClosed();

    public boolean hasVulkan() {                            // 0x401000 é a versão 1.1
        return getPackageManager().hasSystemFeature(PackageManager.FEATURE_VULKAN_HARDWARE_VERSION, 0x401000);
    }

    public void showAlert(String title, String message) {   // o título do motor vem em inglês: fica o nome do jogo
        runOnUiThread(() -> new AlertDialog.Builder(this).setTitle(getApplicationInfo().loadLabel(getPackageManager())).setMessage(message)
            .setCancelable(false).setPositiveButton("Fechar", (dialog, which) -> nativeOnAlertClosed()).show());
    }

    public void onBackKeyPressed() { runOnUiThread(() -> moveTaskToBack(true)); }  // como o botão de início: o jogo não se perde

    public float[] getSupportedRefreshRates() {
        Display.Mode[] modes = getWindowManager().getDefaultDisplay().getSupportedModes();
        float[] rates = new float[modes.length];
        for (int i = 0; i < modes.length; i++) rates[i] = modes[i].getRefreshRate();
        return rates;
    }

    public void setRefreshRate(Surface surface, float rate) {
        if (android.os.Build.VERSION.SDK_INT >= 30) surface.setFrameRate(rate, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT);
    }

    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused) getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN
            | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }
}
