package io.super7.touchpad;

import android.content.Context;
import android.content.SharedPreferences;
import android.os.Bundle;
import android.view.View;
import android.view.ViewGroup;
import android.widget.RelativeLayout;
import dev.rexglue.app.ReXActivity;
import java.io.File;
import org.libsdl.app.TouchPadBridge;

/** Starts the game with a touch gamepad. Without start arguments it uses files/game/bodycount.iso. */
public class TouchPadActivity extends ReXActivity {
  private TouchPadView pad;

  private static native void setFps(int fps);

  private static SharedPreferences settings(Context c) { return c.getSharedPreferences("bodycount", MODE_PRIVATE); }

  static int fps(Context c) { return settings(c).getInt("fps", 60); }

  static int switchFps(Context c) {
    final int next = fps(c) == 60 ? 30 : 60;
    settings(c).edit().putInt("fps", next).apply();
    setFps(next);
    return next;
  }

  @Override
  protected void onCreate(Bundle state) {
    super.onCreate(state);
    if (mLayout == null) return;
    setFps(fps(this));
    pad = new TouchPadView(this);
    pad.setVisibility(View.GONE);
    mLayout.addView(pad, new RelativeLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
    TouchPadBridge.install(real -> runOnUiThread(() -> {
      pad.releaseAll();
      pad.setVisibility(real ? View.GONE : View.VISIBLE);
      if (!real) for (int i = 1; i <= 5; i++) pad.postDelayed(pad::sendRest, i * 700L);
    }));
  }

  @Override
  protected void onPause() {
    if (pad != null) pad.releaseAll();
    super.onPause();
  }

  @Override
  protected String[] getArguments() {
    final String[] given = super.getArguments();
    final File iso = new File(getExternalFilesDir(null), "game/bodycount.iso");
    return given.length > 0 || !iso.exists() ? given : new String[] {"--title.game_root=" + iso.getAbsolutePath()};
  }
}
