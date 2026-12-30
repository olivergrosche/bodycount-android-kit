package org.libsdl.app;

import android.view.InputDevice;
import android.view.KeyEvent;

/** Registers the touch overlay with SDL as a gamepad. It is in this package because SDL opens the methods only here. */
public final class TouchPadBridge {
  public static final int LX = 0, LY = 1, RX = 2, RY = 3, LT = 4, RT = 5;
  private static final int ID = 0x7E57;
  private static final int BUTTONS = 0x7FDF; // SDL_GAMEPAD_BUTTON 0..14 without Guide
  private static final int AXES = 0x3F;      // SDL_GAMEPAD_AXIS 0..5: both sticks and the triggers

  public interface Listener { void onRealPad(boolean present); }

  private static final class Handler extends SDLJoystickHandler {
    private final Listener listener;
    private Boolean last;
    Handler(Listener l) { listener = l; }
    @Override
    synchronized void pollInputDevices() { // SDL calls this at start and then every few seconds
      super.pollInputDevices();
      final boolean real = hasRealPad();
      if (real) {
        if (last == null || !last) SDLControllerManager.nativeRemoveJoystick(ID);
      } else { // SDL ignores a second registration
        SDLControllerManager.nativeAddJoystick(ID, "Touch-Gamepad", "super7-touchpad", 0x1209, 0x7E57,
            BUTTONS, 6, AXES, 0, false, false, false, false);
      }
      if (last == null || last != real) { last = real; listener.onRealPad(real); }
    }
  }

  private static boolean hasRealPad() {
    for (int id : InputDevice.getDeviceIds()) {
      final InputDevice d = InputDevice.getDevice(id);
      if (d == null || d.isVirtual()) continue;
      final int s = d.getSources();
      if ((s & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
          && (s & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK
          && d.hasKeys(KeyEvent.KEYCODE_BUTTON_A)[0]) return true;
    }
    return false;
  }

  public static void install(Listener listener) { SDLControllerManager.mJoystickHandler = new Handler(listener); }

  public static void button(int keycode, boolean down) {
    if (down) SDLControllerManager.onNativePadDown(ID, keycode, 0);
    else SDLControllerManager.onNativePadUp(ID, keycode, 0);
  }

  public static void axis(int axis, float value) { SDLControllerManager.onNativeJoy(ID, axis, value); }

  private TouchPadBridge() {}
}
