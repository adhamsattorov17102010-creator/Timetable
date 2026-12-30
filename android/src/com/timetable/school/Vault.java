package com.timetable.school;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import java.security.KeyStore;
import java.util.*;
import javax.crypto.*;
import javax.crypto.spec.GCMParameterSpec;
import static java.nio.charset.StandardCharsets.UTF_8;

final class Vault {
    private static final String ID="timetable-sealed-sync-v1";
    private static SecretKey deviceKey()throws Exception{
        KeyStore ks=KeyStore.getInstance("AndroidKeyStore");ks.load(null);
        if(ks.containsAlias(ID))return (SecretKey)ks.getKey(ID,null);
        KeyGenerator gen=KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES,"AndroidKeyStore");
        gen.init(new KeyGenParameterSpec.Builder(ID,KeyProperties.PURPOSE_ENCRYPT|KeyProperties.PURPOSE_DECRYPT)
            .setKeySize(256).setBlockModes(KeyProperties.BLOCK_MODE_GCM).setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build());
        return gen.generateKey();
    }
    static String protect(String raw)throws Exception{
        Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");
        cipher.init(Cipher.ENCRYPT_MODE,deviceKey());
        byte[] iv=cipher.getIV();
        if(iv.length!=12)throw new IllegalStateException();
        byte[] encrypted=cipher.doFinal(raw.getBytes(UTF_8));
        byte[] combined=Arrays.copyOf(iv,12+encrypted.length);
        System.arraycopy(encrypted,0,combined,12,encrypted.length);
        return "v1."+Base64.getEncoder().encodeToString(combined);
    }
    static String open(String value)throws Exception{
        if(!value.startsWith("v1."))return value;
        byte[] packed=Base64.getDecoder().decode(value.substring(3));
        Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");
        cipher.init(Cipher.DECRYPT_MODE,deviceKey(),new GCMParameterSpec(128,packed,0,12));
        return new String(cipher.doFinal(packed,12,packed.length-12),UTF_8);
    }
}
