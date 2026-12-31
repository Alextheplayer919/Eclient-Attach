package com.astral.host;

import android.content.Context;
import android.content.res.AssetFileDescriptor;
import android.media.AudioAttributes;
import android.media.SoundPool;
import android.util.Log;
import java.io.IOException;

/** Pop sounds played for the Pop Sound module; loaded once from APK assets. */
public final class AstralSound {
    private static final String TAG = "AstralSound";
    private static SoundPool pool;
    private static int poofId, lolzId;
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
        pending = 2;
        failed = 0;
        ready = false;
        created.setOnLoadCompleteListener((SoundPool soundPool, int sampleId, int status) -> {
            if (status != 0) {
                failed++;
                Log.e(TAG, "Failed to decode pop sound id=" + sampleId + " (status=" + status + ")");
            }
            int left = --pending;
            if (left == 0) {
                if (failed == 0) {
                    ready = true;
                    Log.i(TAG, "Pop sounds ready");
                } else {
                    Log.e(TAG, "Pop sounds unusable; drop astral_sounds/poof.ogg and lolz.wav into the APK assets");
                }
            }
        });
        poofId = load(created, context, "astral_sounds/poof.ogg");
        lolzId = load(created, context, "astral_sounds/lolz.wav");
        if (poofId == 0 || lolzId == 0) {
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

    /** variant 0 = poof, 1 = lolz; no-ops until both sounds are decoded. */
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
        int id = variant == 1 ? lolzId : poofId;
        if (id != 0) current.play(id, 1.0f, 1.0f, 1, 0, 1.0f);
    }
}
