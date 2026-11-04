import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.zip.*;

public class PK2Extract {

    static byte[] data;
    static String pk2Path;

    public static void main(String[] args) throws Exception {
        if (args.length < 1) {
            System.out.println("Usage: PK2Extract <pk2file> [outputDir]");
            return;
        }
        pk2Path = args[0];
        String outputDir = args.length > 1 ? args[1] : "E:/clientjoymax/Silkroad/_server_reconstruction_v2/research/ghidra_phase2/pk2_extract";
        data = Files.readAllBytes(Paths.get(pk2Path));

        PrintWriter out = new PrintWriter(new FileWriter(outputDir + "/pk2_analysis.txt"));

        out.println("=== PK2 ANALYSIS: " + pk2Path + " ===");
        out.println("File size: " + data.length + " bytes");
        out.println("SHA256: " + getSHA256(pk2Path));
        out.println("");

        // Check magic
        byte[] joyMaxSig = "JoyMax File Manager!\n".getBytes();
        if (indexOf(data, joyMaxSig, 0) == 0) {
            out.println("MAGIC: CONFIRMED - JoyMax File Manager!\\n at offset 0");
        } else {
            out.println("MAGIC: NOT FOUND at offset 0");
            int sigIdx = indexOf(data, joyMaxSig, 0);
            if (sigIdx >= 0) out.println("  Found at offset: 0x" + Integer.toHexString(sigIdx));
        }
        out.println("");

        // Header analysis
        out.println("=== HEADER (first 256 bytes) ===");
        for (int i = 0; i < 256; i += 16) {
            out.println(String.format("0x%08x: %s", i, bytesToHex(data, i, Math.min(i + 16, data.length))));
        }
        out.println("");

        // Constant field at 0x23
        int constField = readLE32(data, 0x23);
        out.println("Constant field at 0x23: 0x" + Integer.toHexString(constField) + " (" + constField + ")");
        out.println("");

        // Try to find directory structure
        // PK2 format: header + encrypted/compressed data + directory at end?
        // Let's scan for potential directory entries
        out.println("=== DIRECTORY STRUCTURE SEARCH ===");
        
        // Look for patterns that could be directory entries
        // A directory entry might be: [name_offset][file_offset][file_size][flags]
        // Let's scan for sequences that look like valid file references
        
        // Search for zlib magic (0x78 0x9C or 0x78 0x01 etc.)
        out.println("=== ZLIB STREAM SEARCH ===");
        int zlibCount = 0;
        for (int i = 0; i < data.length - 2; i++) {
            if (data[i] == 0x78 && (data[i+1] == 0x9C || data[i+1] == 0x01 || data[i+1] == 0xDA || data[i+1] == 0x5E)) {
                if (zlibCount < 20) {
                    out.println("  Possible zlib stream at 0x" + Integer.toHexString(i) + 
                                " (CMF=0x" + Integer.toHexString(data[i] & 0xFF) + 
                                ", FLG=0x" + Integer.toHexString(data[i+1] & 0xFF) + ")");
                }
                zlibCount++;
            }
        }
        out.println("  Total possible zlib streams: " + zlibCount);
        out.println("");

        // Try to find file names (ASCII strings with extensions)
        out.println("=== FILE NAME CANDIDATES ===");
        List<StringInfo> strings = scanAsciiStrings(data, 4);
        int extCount = 0;
        for (StringInfo si : strings) {
            String t = si.text.toLowerCase();
            if (t.endsWith(".bmd") || t.endsWith(".xx") || t.endsWith(".txt") || 
                t.endsWith(".xml") || t.endsWith(".smc") || t.endsWith(".ani") ||
                t.endsWith(".eix") || t.endsWith(".epk") || t.endsWith(".col") ||
                t.endsWith(".npc") || t.endsWith(".mob") || t.endsWith(".skill") ||
                t.endsWith(".item") || t.endsWith(".map") || t.endsWith(".gnd") ||
                t.endsWith(".att") || t.endsWith(".dlg") || t.endsWith(".pk2")) {
                if (extCount < 50) {
                    out.println("  0x" + Long.toHexString(si.addr) + "  " + si.text);
                }
                extCount++;
            }
        }
        out.println("  Total files with known extensions: " + extCount);
        out.println("");

        // Try to find the end-of-archive directory
        // Many PK2 formats put the directory at the end
        out.println("=== END-OF-ARCHIVE ANALYSIS (last 4096 bytes) ===");
        int tailStart = Math.max(0, data.length - 4096);
        for (int i = tailStart; i < data.length; i += 16) {
            out.println(String.format("0x%08x: %s", i, bytesToHex(data, i, Math.min(i + 16, data.length))));
        }
        out.println("");

        out.close();
        System.out.println("PK2 analysis complete. Output: pk2_analysis.txt");
    }

    static String getSHA256(String path) throws Exception {
        java.security.MessageDigest md = java.security.MessageDigest.getInstance("SHA-256");
        byte[] hash = md.digest(Files.readAllBytes(Paths.get(path)));
        StringBuilder sb = new StringBuilder();
        for (byte b : hash) sb.append(String.format("%02x", b));
        return sb.toString();
    }

    static int indexOf(byte[] haystack, byte[] needle, int start) {
        for (int i = start; i <= haystack.length - needle.length; i++) {
            boolean found = true;
            for (int j = 0; j < needle.length; j++) {
                if (haystack[i + j] != needle[j]) { found = false; break; }
            }
            if (found) return i;
        }
        return -1;
    }

    static int readLE32(byte[] b, int off) {
        return (b[off] & 0xFF) | ((b[off+1] & 0xFF) << 8) | ((b[off+2] & 0xFF) << 16) | ((b[off+3] & 0xFF) << 24);
    }

    static List<StringInfo> scanAsciiStrings(byte[] data, int minLen) {
        List<StringInfo> result = new ArrayList<>();
        int i = 0;
        while (i < data.length) {
            if (data[i] >= 32 && data[i] <= 126) {
                int j = i;
                StringBuilder sb = new StringBuilder();
                while (j < data.length && data[j] >= 32 && data[j] <= 126) {
                    sb.append((char) data[j]);
                    j++;
                }
                if (sb.length() >= minLen) {
                    result.add(new StringInfo(i, sb.toString()));
                }
                i = j;
            } else {
                i++;
            }
        }
        return result;
    }

    static String bytesToHex(byte[] data, int start, int end) {
        StringBuilder sb = new StringBuilder();
        for (int i = start; i < end; i++) {
            sb.append(String.format("%02x ", data[i]));
        }
        return sb.toString();
    }

    static class StringInfo {
        long addr; String text;
        StringInfo(long a, String t) { addr = a; text = t; }
    }
}
