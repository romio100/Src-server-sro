import java.io.*;
import java.nio.file.*;
import java.util.*;

public class PK2PatternVerify {

    static final byte[] PATTERN = {0x5F, 0x0A, 0x39, (byte)0xBE, (byte)0xA2, (byte)0xF0, 0x6A, 0x2F};

    public static void main(String[] args) throws Exception {
        if (args.length < 1) {
            System.out.println("Usage: PK2PatternVerify <pk2file> [startOffsetHex] [lengthHex]");
            return;
        }
        String pk2Path = args[0];
        long start = args.length > 1 ? Long.decode(args[1]) : 0x100L;
        int length = args.length > 2 ? Integer.decode(args[2]) : 0x400;

        System.out.println("=== PATTERN VERIFICATION: " + pk2Path + " ===");
        System.out.println("Region: offset 0x" + Long.toHexString(start) + " length " + length + " bytes");
        System.out.println("Pattern: " + bytesToHex(PATTERN));
        System.out.println("");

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

            // Find all occurrences
            List<Long> occurrences = new ArrayList<>();
            for (int i = 0; i <= data.length - PATTERN.length; i++) {
                boolean match = true;
                for (int j = 0; j < PATTERN.length; j++) {
                    if (data[i + j] != PATTERN[j]) { match = false; break; }
                }
                if (match) occurrences.add(start + i);
            }

            System.out.println("Total occurrences: " + occurrences.size());
            if (!occurrences.isEmpty()) {
                // Check periodicity
                List<Long> gaps = new ArrayList<>();
                for (int i = 1; i < occurrences.size(); i++) {
                    gaps.add(occurrences.get(i) - occurrences.get(i-1));
                }
                System.out.println("Gaps between occurrences: " + gaps);
                
                // Most common gap
                Map<Long, Integer> gapCounts = new HashMap<>();
                for (long g : gaps) gapCounts.put(g, gapCounts.getOrDefault(g, 0) + 1);
                long mostCommonGap = 0;
                int maxCount = 0;
                for (Map.Entry<Long, Integer> e : gapCounts.entrySet()) {
                    if (e.getValue() > maxCount) { maxCount = e.getValue(); mostCommonGap = e.getKey(); }
                }
                System.out.println("Most common gap: " + mostCommonGap + " (" + maxCount + " times)");
                System.out.println("All unique gaps: " + new HashSet<>(gaps));
            }

            // Hex dump first 0x200 bytes of region
            System.out.println("");
            System.out.println("=== HEX DUMP (first 0x200 bytes from offset 0x" + Long.toHexString(start) + ") ===");
            for (int i = 0; i < Math.min(totalRead, 0x200); i += 16) {
                int end = Math.min(i + 16, totalRead);
                StringBuilder hex = new StringBuilder();
                StringBuilder asc = new StringBuilder();
                for (int j = i; j < end; j++) {
                    hex.append(String.format("%02x ", data[j]));
                    char c = (char) data[j];
                    asc.append(c >= 32 && c <= 126 ? c : '.');
                }
                System.out.println(String.format("0x%06X: %-48s %s", start + i, hex.toString().trim(), asc));
            }
        }

        // Cross-archive comparison
        System.out.println("");
        System.out.println("=== CROSS-ARCHIVE COMPARISON ===");
        String[] archives = {"Data.pk2", "Map.pk2", "Music.pk2", "Particles.pk2"};
        for (String arch : archives) {
            String path = "E:/clientjoymax/Silkroad/" + arch;
            if (!Files.exists(Paths.get(path))) {
                System.out.println(arch + ": NOT FOUND");
                continue;
            }
            try (RandomAccessFile raf = new RandomAccessFile(path, "r")) {
                raf.seek(start);
                byte[] chunk = new byte[Math.min(length, (int)(raf.length() - start))];
                raf.readFully(chunk);
                int count = 0;
                for (int i = 0; i <= chunk.length - PATTERN.length; i++) {
                    boolean match = true;
                    for (int j = 0; j < PATTERN.length; j++) {
                        if (chunk[i + j] != PATTERN[j]) { match = false; break; }
                    }
                    if (match) count++;
                }
                System.out.println(arch + ": " + count + " occurrences at offset 0x" + Long.toHexString(start));
            } catch (Exception e) {
                System.out.println(arch + ": ERROR " + e.getMessage());
            }
        }

        // XOR hypothesis test
        System.out.println("");
        System.out.println("=== XOR DECRYPTION TEST (key=" + bytesToHex(PATTERN) + ") ===");
        try (RandomAccessFile raf = new RandomAccessFile(pk2Path, "r")) {
            raf.seek(start);
            byte[] data = new byte[Math.min(256, length)];
            raf.readFully(data);
            byte[] decrypted = new byte[data.length];
            for (int i = 0; i < data.length; i++) {
                decrypted[i] = (byte)(data[i] ^ PATTERN[i % PATTERN.length]);
            }
            System.out.println("First 64 bytes XOR-decrypted:");
            StringBuilder hex = new StringBuilder();
            StringBuilder asc = new StringBuilder();
            for (int i = 0; i < decrypted.length; i++) {
                hex.append(String.format("%02x ", decrypted[i]));
                char c = (char) decrypted[i];
                asc.append(c >= 32 && c <= 126 ? c : '.');
                if ((i + 1) % 16 == 0) {
                    System.out.println("  " + hex.toString().trim() + "  " + asc);
                    hex.setLength(0);
                    asc.setLength(0);
                }
            }
            if (hex.length() > 0) System.out.println("  " + hex.toString().trim() + "  " + asc);

            // Check if decrypted looks like directory entries
            System.out.println("");
            System.out.println("=== XOR-DECRYPTED ANALYSIS ===");
            int printable = 0;
            for (byte b : decrypted) {
                if (b >= 32 && b <= 126) printable++;
            }
            System.out.println("Printable chars: " + printable + "/" + decrypted.length + " (" + 
                               String.format("%.1f", (double)printable/decrypted.length*100) + "%)");
        }
    }

    static String bytesToHex(byte[] data) {
        StringBuilder sb = new StringBuilder();
        for (byte b : data) sb.append(String.format("%02x ", b));
        return sb.toString().trim();
    }
}
