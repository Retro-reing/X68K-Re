// Copyright (c) 2026 Retro-reing <retro@nextwired.com>
package com.x68kre.clean

import android.app.Activity
import android.app.ActivityOptions
import android.content.Context
import android.content.Intent
import android.hardware.display.DisplayManager
import android.os.Handler
import android.os.Looper
import android.util.Log
import android.view.Display
import java.lang.ref.WeakReference

object DualDisplayManager {
    private var displayManager: DisplayManager? = null
    private var listener: DisplayManager.DisplayListener? = null
    private var keyboardActivityRef: WeakReference<KeyboardActivity>? = null

    @Volatile var isKeyboardInForeground: Boolean = false
    @Volatile var keyboardAutoHiddenByMain: Boolean = false
    @Volatile var isSwappingDisplays: Boolean = false
        private set

    fun registerKeyboardActivity(activity: KeyboardActivity) {
        keyboardActivityRef = WeakReference(activity)
    }

    fun unregisterKeyboardActivity(activity: KeyboardActivity) {
        if (keyboardActivityRef?.get() === activity) {
            keyboardActivityRef = null
            isKeyboardInForeground = false
        }
    }

    fun moveKeyboardToBackgroundIfVisible() {
        if (isSwappingDisplays) return
        val kb = keyboardActivityRef?.get() ?: return
        if (!kb.isFinishing && !kb.isDestroyed && isKeyboardInForeground) {
            keyboardAutoHiddenByMain = true
            kb.moveTaskToBack(true)
        }
    }

    fun getPreferredDisplays(context: Context, swapDisplays: Boolean): Pair<Int, Int?> {
        val dm = context.getSystemService(Context.DISPLAY_SERVICE) as DisplayManager
        val displays = dm.displays.filter { it.isValid }.sortedBy { it.displayId }
        val defaultId = Display.DEFAULT_DISPLAY
        val secondary = displays.firstOrNull { it.displayId != defaultId }
        if (secondary == null) {
            return defaultId to null
        }
        return if (!swapDisplays) {
            defaultId to secondary.displayId
        } else {
            secondary.displayId to defaultId
        }
    }

    fun getSecondaryDisplayId(activity: Activity): Int? {
        val currentId = activity.display?.displayId ?: Display.DEFAULT_DISPLAY
        val dm = activity.getSystemService(Context.DISPLAY_SERVICE) as DisplayManager
        val others = dm.displays.filter { it.isValid && it.displayId != currentId }
        return others.firstOrNull()?.displayId
    }

    fun launchKeyboardOnDisplay(context: Context, targetDisplayId: Int) {
        try {
            keyboardAutoHiddenByMain = false
            val intent = Intent(context, KeyboardActivity::class.java).apply {
                addFlags(
                    Intent.FLAG_ACTIVITY_NEW_TASK or
                    Intent.FLAG_ACTIVITY_MULTIPLE_TASK or
                    Intent.FLAG_ACTIVITY_SINGLE_TOP
                )
            }
            val options = ActivityOptions.makeBasic().apply {
                launchDisplayId = targetDisplayId
            }
            context.startActivity(intent, options.toBundle())
        } catch (e: Exception) {
            e.printStackTrace()
        }
    }

    fun relaunchForSwap(context: Context, swapDisplays: Boolean) {
        isSwappingDisplays = true
        val handler = Handler(Looper.getMainLooper())
        handler.postDelayed({ isSwappingDisplays = false }, 1500L)

        val (mainDisplayId, kbDisplayId) = getPreferredDisplays(context, swapDisplays)
        Log.e("X68KCleanDiag", "relaunchForSwap: swap=$swapDisplays main=$mainDisplayId kb=$kbDisplayId")
        try {
            val mainIntent = Intent(context, MainActivity::class.java).apply {
                addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TOP)
            }
            val mainOpts = ActivityOptions.makeBasic().apply {
                launchDisplayId = mainDisplayId
            }
            if (kbDisplayId == null) {
                context.startActivity(mainIntent, mainOpts.toBundle())
            } else if (mainDisplayId == Display.DEFAULT_DISPLAY) {
                // Returning MainActivity to top screen (Display 0): place KeyboardActivity on secondary first,
                // then bring MainActivity to Display 0 second so Display 0 holds focus when AAudio reopens.
                launchKeyboardOnDisplay(context, kbDisplayId)
                handler.postDelayed({
                    context.startActivity(mainIntent, mainOpts.toBundle())
                }, 200L)
            } else {
                // Moving MainActivity to bottom screen (secondary): place MainActivity first,
                // then bring KeyboardActivity to Display 0 second.
                context.startActivity(mainIntent, mainOpts.toBundle())
                handler.postDelayed({
                    launchKeyboardOnDisplay(context, kbDisplayId)
                }, 200L)
            }
            handler.postDelayed({
                EmulatorController.reopenAudioAfterSwap(context.applicationContext)
            }, 650L)
            handler.postDelayed({
                EmulatorController.ensureAudioRunning(context.applicationContext)
            }, 1250L)
        } catch (e: Exception) {
            e.printStackTrace()
            isSwappingDisplays = false
        }
    }

    fun registerListener(context: Context, onChanged: () -> Unit) {
        unregisterListener()
        val dm = context.applicationContext.getSystemService(Context.DISPLAY_SERVICE) as DisplayManager
        displayManager = dm
        val dl = object : DisplayManager.DisplayListener {
            override fun onDisplayAdded(displayId: Int) = onChanged()
            override fun onDisplayRemoved(displayId: Int) = onChanged()
            override fun onDisplayChanged(displayId: Int) = onChanged()
        }
        listener = dl
        dm.registerDisplayListener(dl, Handler(Looper.getMainLooper()))
    }

    fun unregisterListener() {
        val dm = displayManager
        val dl = listener
        if (dm != null && dl != null) {
            dm.unregisterDisplayListener(dl)
        }
        listener = null
        displayManager = null
    }
}
