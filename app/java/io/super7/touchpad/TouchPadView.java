package io.super7.touchpad;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.os.SystemClock;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewConfiguration;
import java.util.ArrayList;
import java.util.List;
import org.libsdl.app.TouchPadBridge;

/**
 * Split screen: the left half walks (stick under the thumb), swiping on the right half looks around, a tap fires,
 * double tap and hold keeps firing. Buttons come first.
 */
final class TouchPadView extends View {
  private static final long TAP_MS = 250, PULSE_MS = 80, HOLD_MS = 250, RELEASE_MS = 60, TICK_MS = 16;
  // Lengths in screen heights
  private static final float HOLD_REACH = .11f, STICK_REACH = .11f;
  private static final float LOOK_FULL = .012f;   // swipe per tick that moves the look stick all the way
  private static final float LOOK_BACKLOG = .12f; // the most swipe that is caught up on later
  private static final float LOOK_DEAD = .22f;    // skips the dead zone of the stick in the game

  private static final int FPS = -1;

  private static final class Key {
    String label; final int code; final boolean right, toggle; final float dx, dy, r;
    float x, y, rad; int held; boolean on;
    Key(String label, int code, boolean right, float dx, float dy, float r, boolean toggle) {
      this.label = label; this.code = code; this.right = right; this.dx = dx; this.dy = dy; this.r = r; this.toggle = toggle;
    }
  }

  private static final class Finger {
    int id; Key key; boolean moves, looks, mayTap; float downX, downY, x, y, ox, oy; long downAt;
  }

  private final List<Key> keys = new ArrayList<>();
  private final List<Finger> fingers = new ArrayList<>();
  private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG), line = new Paint(Paint.ANTI_ALIAS_FLAG), text = new Paint(Paint.ANTI_ALIAS_FLAG);
  private final float slop;
  private float h;
  private float lookX, lookY;            // swipe not sent yet
  private boolean looking, ticking, fireSent;
  private long fireFrom, fireUntil, fireReleased, lastTap, holdFrom;
  private float lastTapX, lastTapY;
  private Finger holder;                 // keeps firing

  private final Runnable tick = new Runnable() {
    @Override public void run() {
      sendLook();
      sendFire(SystemClock.uptimeMillis());
      ticking = !fingers.isEmpty() || looking || fireUntil != 0 || fireSent;
      if (ticking) postDelayed(this, TICK_MS);
    }
  };

  TouchPadView(Context c) {
    super(c);
    slop = ViewConfiguration.get(c).getScaledTouchSlop();
    fill.setStyle(Paint.Style.FILL);
    line.setStyle(Paint.Style.STROKE);
    text.setTextAlign(Paint.Align.CENTER);
    text.setFakeBoldText(true);
    key("A", KeyEvent.KEYCODE_BUTTON_A, true, .24f, .90f, .056f);
    key("B", KeyEvent.KEYCODE_BUTTON_B, true, .11f, .78f, .056f);
    key("X", KeyEvent.KEYCODE_BUTTON_X, true, .37f, .78f, .056f);
    key("Y", KeyEvent.KEYCODE_BUTTON_Y, true, .24f, .66f, .056f);
    keys.add(new Key("LT", 0, true, .11f, .50f, .070f, true)); // aim: tap for on, tap again for off
    key("RB", KeyEvent.KEYCODE_BUTTON_R1, true, .11f, .31f, .052f);
    key("R3", KeyEvent.KEYCODE_BUTTON_THUMBR, true, .26f, .40f, .046f);
    key("LB", KeyEvent.KEYCODE_BUTTON_L1, false, .11f, .31f, .052f);
    key("L3", KeyEvent.KEYCODE_BUTTON_THUMBL, false, .26f, .40f, .046f);
    key("▲", KeyEvent.KEYCODE_DPAD_UP, false, .20f, .70f, .044f);
    key("▼", KeyEvent.KEYCODE_DPAD_DOWN, false, .20f, .90f, .044f);
    key("◀", KeyEvent.KEYCODE_DPAD_LEFT, false, .10f, .80f, .044f);
    key("▶", KeyEvent.KEYCODE_DPAD_RIGHT, false, .30f, .80f, .044f);
    key("BACK", KeyEvent.KEYCODE_BUTTON_SELECT, false, .62f, .07f, .046f);
    key(String.valueOf(TouchPadActivity.fps(c)), FPS, false, .82f, .07f, .036f); // frames per second: 60, or 30 like the original
    key("START", KeyEvent.KEYCODE_BUTTON_START, true, .62f, .07f, .046f);
  }

  private void key(String l, int code, boolean right, float dx, float dy, float r) { keys.add(new Key(l, code, right, dx, dy, r, false)); }

  @Override
  protected void onSizeChanged(int w, int height, int ow, int oh) {
    h = Math.min(w, height);
    line.setStrokeWidth(h * .003f);
    for (Key k : keys) { k.x = k.right ? w - k.dx * h : k.dx * h; k.y = k.dy * height; k.rad = k.r * h; }
    releaseAll();
  }

  @Override
  public boolean onTouchEvent(MotionEvent e) {
    final int i = e.getActionIndex();
    switch (e.getActionMasked()) {
      case MotionEvent.ACTION_DOWN: case MotionEvent.ACTION_POINTER_DOWN: down(e.getPointerId(i), e.getX(i), e.getY(i)); break;
      case MotionEvent.ACTION_MOVE:
        for (int p = 0; p < e.getPointerCount(); p++) move(e.getPointerId(p), e.getX(p), e.getY(p));
        break;
      case MotionEvent.ACTION_UP: case MotionEvent.ACTION_POINTER_UP: up(e.getPointerId(i)); break;
      case MotionEvent.ACTION_CANCEL: releaseAll(); break;
      default: return true;
    }
    if (!ticking) { ticking = true; post(tick); }
    invalidate();
    return true;
  }

  private void down(int id, float x, float y) {
    final long now = SystemClock.uptimeMillis();
    final Finger f = new Finger();
    f.id = id; f.downAt = now; f.downX = f.ox = f.x = x; f.downY = f.oy = f.y = y;
    float best = 1.2f;
    for (Key k : keys) { final float d = (float) Math.hypot(x - k.x, y - k.y) / k.rad; if (d < best) { best = d; f.key = k; } }
    if (f.key != null) {
      f.looks = f.key.right; // swiping on from a button looks around
      if (f.key.code == FPS) f.key.label = String.valueOf(TouchPadActivity.switchFps(getContext()));
      else if (f.key.toggle) { f.key.on = !f.key.on; TouchPadBridge.axis(TouchPadBridge.LT, f.key.on ? 1 : -1); }
      else if (f.key.held++ == 0) TouchPadBridge.button(f.key.code, true);
    } else if (x < getWidth() / 2f) {
      f.moves = true;
      for (Finger o : fingers) if (o.moves) f.moves = false; // a second finger on the left does nothing
    } else {
      f.looks = true;
      if (holder == null && lastTap != 0 && now - lastTap <= HOLD_MS && Math.hypot(x - lastTapX, y - lastTapY) <= HOLD_REACH * h) {
        holder = f;
        holdFrom = Math.max(now, fireReleased + RELEASE_MS);
        lastTap = 0;
      } else f.mayTap = true;
    }
    fingers.add(f);
  }

  private void move(int id, float x, float y) {
    for (Finger f : fingers) {
      if (f.id != id || (f.x == x && f.y == y)) continue;
      if (f.looks && Math.hypot(x - f.downX, y - f.downY) > (f.key != null ? slop : 0)) { lookX += x - f.x; lookY += y - f.y; }
      f.x = x; f.y = y;
      if (f.mayTap && Math.hypot(x - f.downX, y - f.downY) > slop) f.mayTap = false;
      if (f.moves) {
        final float reach = STICK_REACH * h, d = (float) Math.hypot(x - f.ox, y - f.oy);
        if (d > reach) { f.ox = x - (x - f.ox) * reach / d; f.oy = y - (y - f.oy) * reach / d; }
        axes(TouchPadBridge.LX, (x - f.ox) / reach, (y - f.oy) / reach);
      }
    }
  }

  private void up(int id) {
    final long now = SystemClock.uptimeMillis();
    for (int i = 0; i < fingers.size(); i++) {
      final Finger f = fingers.get(i);
      if (f.id != id) continue;
      fingers.remove(i);
      release(f);
      if (f.mayTap && now - f.downAt <= TAP_MS) { fireTap(now); tapped(now, f); }
      if (f == holder) {
        holder = null;
        if (now < holdFrom) fireTap(now); else fireReleased = Math.max(fireReleased, now);
        if (now - f.downAt <= TAP_MS) tapped(now, f);
      }
      return;
    }
  }

  private void tapped(long now, Finger f) { lastTap = now; lastTapX = f.x; lastTapY = f.y; }

  private void fireTap(long now) {
    fireFrom = Math.max(now, fireReleased + RELEASE_MS);
    fireUntil = fireFrom + PULSE_MS;
    fireReleased = Math.max(fireReleased, fireUntil);
  }

  private void sendFire(long now) {
    final boolean fire = (fireUntil != 0 && now >= fireFrom && now < fireUntil) || (holder != null && now >= holdFrom);
    if (fireUntil != 0 && now >= fireUntil) fireUntil = 0;
    if (fire != fireSent) { fireSent = fire; TouchPadBridge.axis(TouchPadBridge.RT, fire ? 1 : -1); }
  }

  /** Turns the swipe into stick movement. When the finger stops, the view stops. */
  private void sendLook() {
    final float d = (float) Math.hypot(lookX, lookY), full = LOOK_FULL * h;
    if (d < 1) {
      if (looking) { looking = false; axes(TouchPadBridge.RX, 0, 0); }
      lookX = lookY = 0;
      return;
    }
    looking = true;
    final float part = Math.min(1, d / full), out = LOOK_DEAD + (1 - LOOK_DEAD) * part;
    axes(TouchPadBridge.RX, lookX / d * out, lookY / d * out);
    final float rest = Math.min(Math.max(0, d - full), LOOK_BACKLOG * h) / d;
    lookX *= rest;
    lookY *= rest;
  }

  private static void axes(int first, float x, float y) {
    TouchPadBridge.axis(first, Math.max(-1, Math.min(1, x)));
    TouchPadBridge.axis(first + 1, Math.max(-1, Math.min(1, y)));
  }

  private void release(Finger f) {
    if (f.key != null && f.key.code != FPS && !f.key.toggle && --f.key.held == 0) TouchPadBridge.button(f.key.code, false);
    if (f.moves) axes(TouchPadBridge.LX, 0, 0);
  }

  void releaseAll() {
    for (Finger f : fingers) release(f);
    fingers.clear();
    holder = null;
    lookX = lookY = 0;
    fireUntil = lastTap = 0;
    for (Key k : keys) k.on = false;
    TouchPadBridge.axis(TouchPadBridge.LT, -1);
    TouchPadBridge.axis(TouchPadBridge.RT, -1);
    fireSent = false;
    invalidate();
  }

  /** Rest position of the triggers. SDL knows it only after the first values. */
  void sendRest() { if (fingers.isEmpty() && !fireSent) releaseAll(); }

  @Override
  protected void onDraw(Canvas c) {
    for (Key k : keys) {
      fill.setColor(k.held > 0 || k.on ? 0x66FFFFFF : 0x26000000);
      line.setColor(0x60FFFFFF);
      text.setColor(0xA0FFFFFF);
      text.setTextSize(k.rad * (k.label.length() > 2 ? .52f : .8f));
      c.drawCircle(k.x, k.y, k.rad, fill);
      c.drawCircle(k.x, k.y, k.rad, line);
      c.drawText(k.label, k.x, k.y - (text.ascent() + text.descent()) / 2, text);
    }
    for (Finger f : fingers) {
      if (!f.moves) continue;
      line.setColor(0x60FFFFFF);
      fill.setColor(0x40FFFFFF);
      c.drawCircle(f.ox, f.oy, STICK_REACH * h, line);
      c.drawCircle(f.x, f.y, STICK_REACH * h * .45f, fill);
    }
  }
}
