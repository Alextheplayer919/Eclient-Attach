package com.astral.host;

import android.content.Context;
import android.content.res.AssetFileDescriptor;
import android.media.AudioAttributes;
import android.media.SoundPool;
import android.util.Log;
import java.io.IOException;

/** Pop/hit sounds played for the Pop Sound module; loaded once from APK assets. */
public final class AstralSound {
    private static final String TAG = "AstralSound";
    private static final String[] SOUND_PATHS = {
            "astral_sounds/poof.ogg",
            "astral_sounds/lolz.wav",
            "astral_sounds/totem_pop.ogg",
            "astral_sounds/use_totem.ogg",
    };
    private static SoundPool pool;
    private static final int[] soundIds = new int[SOUND_PATHS.length];
    private static int pending;
    private static int failed;
    private static volatile boolean ready;
    private static Context appContext;

    private AstralSound() { }

    public static synchronized void init(Context context) {
        if (pool != null) return;
        appContext = context.getApplicationContext();
        AudioAttributes attributes = new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_GAME)
                .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                .build();
        SoundPool created = new SoundPool.Builder()
                .setMaxStreams(4)
                .setAudioAttributes(attributes)
                .build();
        pending = SOUND_PATHS.length;
        failed = 0;
        ready = false;
        created.setOnLoadCompleteListener((SoundPool soundPool, int sampleId, int status) -> {
            if (status != 0) {
                failed++;
                Log.e(TAG, "Failed to decode sound id=" + sampleId + " (status=" + status + ")");
            }
            int left = --pending;
            if (left == 0) {
                ready = true;
                if (failed == 0) Log.i(TAG, "Pop sounds ready");
                else Log.e(TAG, failed + " pop sound(s) failed to decode; the rest still work");
            }
        });
        boolean anyLoaded = false;
        for (int i = 0; i < SOUND_PATHS.length; i++) {
            soundIds[i] = load(created, context, SOUND_PATHS[i]);
            if (soundIds[i] != 0) anyLoaded = true;
        }
        if (!anyLoaded) {
            created.release();
            Log.e(TAG, "Pop sounds missing from APK assets; module will be silent");
            return;
        }
        pool = created;
    }

    private static int load(SoundPool soundPool, Context context, String path) {
        try (AssetFileDescriptor descriptor = context.getAssets().openFd(path)) {
            return soundPool.load(descriptor, 1);
        } catch (IOException e) {
            Log.e(TAG, "Unable to open asset " + path, e);
            return 0;
        }
    }

    /** variant 0..3 = pool order (poof, lolz, totem_pop, use_totem); no-ops until decoded. */
    public static void play(int variant) {
        if (!ready) {
            // After a process restart soonest after the resume broadcast, the
            // pool may not have decoded yet — kick it once here rather than
            // silently dropping the tap.
            Context context = appContext;
            if (context != null && pool == null) init(context);
            return;
        }
        SoundPool current = pool;
        if (current == null) return;
        if (variant < 0 || variant >= soundIds.length) return;
        int id = soundIds[variant];
        if (id != 0) current.play(id, 1.0f, 1.0f, 1, 0, 1.0f);
    }
}
