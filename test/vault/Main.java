package com.beatgames.beatsaber;
public class Main extends android.app.Activity {
    static { System.loadLibrary("vaulttest"); }
    static native void run();
    @Override protected void onCreate(android.os.Bundle b) { super.onCreate(b); ownIv(); run(); }
    // Why Store.cpp lets the keystore choose the IV
    static void ownIv() {
        String said = "accepted";
        try {
            javax.crypto.KeyGenerator g = javax.crypto.KeyGenerator.getInstance("AES", "AndroidKeyStore");
            g.init(new android.security.keystore.KeyGenParameterSpec.Builder("test_iv", 3).setBlockModes("GCM").setEncryptionPaddings("NoPadding").setKeySize(256).build());
            javax.crypto.Cipher c = javax.crypto.Cipher.getInstance("AES/GCM/NoPadding");
            c.init(1, g.generateKey(), new javax.crypto.spec.GCMParameterSpec(128, new byte[12]));
        } catch (Exception e) { said = e.toString(); }
        android.util.Log.i("VaultTest", "note: an IV of our own is " + said);
    }
}
