import java.io.*;
import java.nio.file.*;
import java.security.*;
import java.util.*;

public class PK2Stream {

    public static void main(String[] args) throws Exception {
        if (args.length < 1) {
            System.out.println("Usage: PK2Stream <pk2file>");
            return;
        }
        String pk2Path = args[0];
        String outputDir = "E:/clientjoymax/Silkroad/_server_reconstruction_v2/research/ghidra_phase2/pk2_extract";
        new File(outputDir).mkdirs();

        PrintWriter out = new PrintWriter(new FileWriter(outputDir + "/" + new File(pk2Path).getName() + "_analysis.txt"));

        out.println("=== PK2 STREAM ANALYSIS: " + pk2Path + " ===");
        
        // SHA256 and file size via streaming
        MessageDigest md = MessageDigest.getInstance("SHA-256");
        long total = 0;
        try (InputStream is = new BufferedInputStream(new FileInputStream(pk2Path))) {
            byte[] buf = new byte[65536];
            int read;
            while ((read = is.read(buf)) > 0) {
                md.update(buf, 0, read);
                total += read;
            }
            byte[] hash = md.digest();
            StringBuilder sb = new StringBuilder();
            for (byte b : hash) sb.append(String.format("%02x", b));
            out.println("File size: " + total + " bytes");
            out.println("SHA256: " + sb.toString());
        }

        // Read first 256 bytes for header
        byte[] header = new byte[256];
        try (InputStream is = new BufferedInputStream(new FileInputStream(pk2Path))) {
            is.read(header, 0, 256);
        }
        out.println("");
        out.println("=== HEADER (first 256 bytes) ===");
        for (int i = 0; i < 256; i += 16) {
            out.println(String.format("0x%08x: %s", i, bytesToHex(header, i, Math.min(i + 16, 256))));
        }

        // Check magic
        byte[] joyMaxSig = "JoyMax File Manager!\n".getBytes();
        boolean magicMatch = true;
        for (int i = 0; i < joyMaxSig.length; i++) {
            if (header[i] != joyMaxSig[i]) { magicMatch = false; break; }
        }
        out.println("");
        out.println("MAGIC: " + (magicMatch ? "CONFIRMED" : "NOT FOUND"));

        // Constant field at 0x23
        int constField = ((header[0x23] & 0xFF) | ((header[0x24] & 0xFF) << 8) | 
                         ((header[0x25] & 0xFF) << 16) | ((header[0x26] & 0xFF) << 24));
        out.println("Constant field at 0x23: 0x" + Integer.toHexString(constField) + " (" + constField + ")");
        out.println("");

        // Scan for zlib streams in chunks
        out.println("=== ZLIB STREAM SCAN ===");
        int zlibCount = 0;
        long fileSize = total;
        int chunkSize = 1048576; // 1MB chunks
        
        for (long chunkStart = 0; chunkStart < fileSize; chunkStart += chunkSize) {
            long chunkEnd = Math.min(fileSize, chunkStart + chunkSize);
            int chunkLen = (int)(chunkEnd - chunkStart);
            byte[] chunk = new byte[chunkLen];
            try (InputStream is = new BufferedInputStream(new FileInputStream(pk2Path))) {
                is.skip(chunkStart);
                is.read(chunk, 0, chunkLen);
            }
            for (int i = 0; i < chunkLen - 2; i++) {
                if (chunk[i] == 0x78 && (chunk[i+1] == 0x9C || chunk[i+1] == 0x01 || 
                                         chunk[i+1] == 0xDA || chunk[i+1] == 0x5E)) {
                    long absPos = chunkStart + i;
                    if (zlibCount < 30) {
                        out.println("  Possible zlib at 0x" + Long.toHexString(absPos) + 
                                    " (CMF=0x" + Integer.toHexString(chunk[i] & 0xFF) + 
                                    ", FLG=0x" + Integer.toHexString(chunk[i+1] & 0xFF) + ")");
                    }
                    zlibCount++;
                }
            }
        }
        out.println("  Total possible zlib streams: " + zlibCount);
        out.println("");

        // Scan tail for directory
        out.println("=== TAIL ANALYSIS (last 64KB) ===");
        long tailStart = Math.max(0, fileSize - 65536);
        byte[] tail = new byte[(int)(fileSize - tailStart)];
        try (InputStream is = new BufferedInputStream(new FileInputStream(pk2Path))) {
            is.skip(tailStart);
            is.read(tail, 0, tail.length);
        }
        for (int i = 0; i < tail.length; i += 16) {
            out.println(String.format("0x%08x: %s", tailStart + i, bytesToHex(tail, i, Math.min(i + 16, tail.length))));
        }

        // Scan tail for ASCII strings that look like file names
        out.println("");
        out.println("=== TAIL FILE NAME CANDIDATES ===");
        int extCount = 0;
        for (int i = 0; i < tail.length - 4; i++) {
            if (tail[i] >= 32 && tail[i] <= 126) {
                int j = i;
                StringBuilder sb = new StringBuilder();
                while (j < tail.length && tail[j] >= 32 && tail[j] <= 126) {
                    sb.append((char) tail[j]);
                    j++;
                }
                String text = sb.toString();
                String tl = text.toLowerCase();
                if (sb.length() >= 4 && 
                    (tl.endsWith(".bmd") || tl.endsWith(".xx") || tl.endsWith(".txt") ||
                     tl.endsWith(".xml") || tl.endsWith(".smc") || tl.endsWith(".ani") ||
                     tl.endsWith(".eix") || tl.endsWith(".epk") || tl.endsWith(".col") ||
                     tl.endsWith(".npc") || tl.endsWith(".mob") || tl.endsWith(".skill") ||
                     tl.endsWith(".item") || tl.endsWith(".map") || tl.endsWith(".gnd") ||
                     tl.endsWith(".att") || tl.endsWith(".dlg"))) {
                    out.println("  0x" + Long.toHexString(tailStart + i) + "  " + text);
                    extCount++;
                }
                i = j;
            }
        }
        out.println("  Total file name candidates: " + extCount);

        out.close();
        System.out.println("PK2 stream analysis complete.");
    }

    static String bytesToHex(byte[] data, int start, int end) {
        StringBuilder sb = new StringBuilder();
        for (int i = start; i < end; i++) {
            sb.append(String.format("%02x ", data[i]));
        }
        return sb.toString();
    }
}
