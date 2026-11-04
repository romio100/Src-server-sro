import java.io.*;
import java.nio.file.*;
import java.util.*;

public class PK2XorDecrypt {

    public static void main(String[] args) throws Exception {
        if (args.length < 3) {
            System.out.println("Usage: PK2XorDecrypt <pk2file> <startOffsetHex> <lengthHex> [keyHex]");
            System.out.println("  If key not provided, uses 5F0A39BEA2F06A2F");
            return;
        }
        String pk2Path = args[0];
        long start = Long.decode(args[1]);
        int length = Integer.decode(args[2]);
        byte[] key;
        if (args.length > 3) {
            key = hexToBytes(args[3]);
        } else {
            key = hexToBytes("5F0A39BEA2F06A2F");
        }

        try (RandomAccessFile raf = new RandomAccessFile(pk2Path, "r")) {
            raf.seek(start);
            byte[] data = new byte[length];
            int totalRead = 0;
            while (totalRead < length) {
                int r = raf.read(data, totalRead, Math.min(length - totalRead, 65536));
                if (r < 0) break;
                totalRead += r;
            }
            data = Arrays.copyOf(data, totalRead);

            // XOR decrypt
            byte[] decrypted = new byte[data.length];
            for (int i = 0; i < data.length; i++) {
                decrypted[i] = (byte)(data[i] ^ key[i % key.length]);
            }

            // Print hex dump with ASCII
            System.out.println("=== XOR Decrypt: " + pk2Path + " offset 0x" + Long.toHexString(start) + " length " + totalRead + " ===");
            System.out.println("Key: " + bytesToHex(key));
            System.out.println("");

            for (int i = 0; i < decrypted.length; i += 16) {
                int end = Math.min(i + 16, decrypted.length);
                StringBuilder hex = new StringBuilder();
                StringBuilder asc = new StringBuilder();
                for (int j = i; j < end; j++) {
                    hex.append(String.format("%02x ", decrypted[j]));
                    char c = (char) decrypted[j];
                    asc.append(c >= 32 && c <= 126 ? c : '.');
                }
                System.out.println(String.format("0x%06X: %-48s %s", start + i, hex.toString().trim(), asc));
            }

            // Search for file extensions in decrypted data
            System.out.println("");
            System.out.println("=== FILE EXTENSION SEARCH ===");
            String[] exts = {".bmd", ".xx", ".txt", ".xml", ".smc", ".ani", ".eix", ".epk", ".col", 
                            ".npc", ".mob", ".skill", ".item", ".map", ".gnd", ".att", ".dlg"};
            String decStr = new String(decrypted, java.nio.charset.StandardCharsets.ISO_8859_1);
            for (String ext : exts) {
                int idx = 0;
                while ((idx = decStr.indexOf(ext, idx)) >= 0) {
                    int nameStart = Math.max(0, idx - 32);
                    String context = decStr.substring(nameStart, Math.min(decStr.length(), idx + ext.length()));
                    System.out.println("  Found '" + ext + "' at offset 0x" + Long.toHexString(start + idx) + 
                                       ": ... " + context);
                    idx += ext.length();
                }
            }
        }
    }

    static byte[] hexToBytes(String hex) {
        byte[] bytes = new byte[hex.length() / 2];
        for (int i = 0; i < bytes.length; i++) {
            bytes[i] = (byte) Integer.parseInt(hex.substring(i * 2, i * 2 + 2), 16);
        }
        return bytes;
    }

    static String bytesToHex(byte[] data) {
        StringBuilder sb = new StringBuilder();
        for (byte b : data) sb.append(String.format("%02x", b));
        return sb.toString();
    }
}
