// SPDX-License-Identifier: MIT
// A janela do Android em volta do jogo. O jogo é a biblioteca em C++; aqui fica só o que o sistema não oferece a ela. Os métodos
// públicos são chamados pelo nome, de motor/forge/Common_3/OS/Android/AndroidBase.cpp.
package io.github.cytsts.atelie;

import android.app.AlertDialog;
import android.app.NativeActivity;
import android.os.Bundle;
import android.os.PowerManager;
import android.view.Surface;
import android.view.View;
import android.view.WindowManager;

public final class AtelieActivity extends NativeActivity {
    private static native void nativeOnAlertClosed();
    private static native void nativeThermalEvent(int status);

    @Override protected void onCreate(Bundle state) {
        System.loadLibrary("jogo");                         // antes da NativeActivity, que a abre sem ligar os métodos de cima
        getWindow().getAttributes().layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        super.onCreate(state);
        fillScreen();
        getSystemService(PowerManager.class).addThermalStatusListener(AtelieActivity::nativeThermalEvent);
    }

    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused) fillScreen();                          // um aviso ou o teclado trazem as barras de volta
    }

    // Jeito antigo, e ainda o único que serve do Android 10 ao de hoje.
    @SuppressWarnings("deprecation") private void fillScreen() {
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
            | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }

    public void showAlert(String title, String message) {
        runOnUiThread(() -> new AlertDialog.Builder(this).setTitle(title).setMessage(message).setCancelable(false)
            .setPositiveButton("Fechar", (dialog, which) -> nativeOnAlertClosed()).show());
    }

    @SuppressWarnings("deprecation") public float[] getSupportedRefreshRates() { return new float[] {getWindowManager().getDefaultDisplay().getRefreshRate()}; }
    public void setRefreshRate(Surface surface, float rate) {
        if (android.os.Build.VERSION.SDK_INT >= 30) surface.setFrameRate(rate, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT);
    }
}
