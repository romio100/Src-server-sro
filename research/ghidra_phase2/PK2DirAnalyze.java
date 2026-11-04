import java.io.*;
import java.nio.file.*;
import java.util.*;

public class PK2DirAnalyze {

    static final byte[] NULL_MARKER = {0x5F, 0x0A, 0x39, (byte)0xBE, (byte)0xA2, (byte)0xF0, 0x6A, 0x2F};

    public static void main(String[] args) throws Exception {
        if (args.length < 1) {
            System.out.println("Usage: PK2DirAnalyze <pk2file> [startOffsetHex] [numSlots]");
            return;
        }
        String pk2Path = args[0];
        long start = args.length > 1 ? Long.decode(args[1]) : 0x100L;
        int numSlots = args.length > 2 ? Integer.parseInt(args[2]) : 200;

        System.out.println("=== DIRECTORY ENTRY ANALYSIS: " + pk2Path + " ===");
        System.out.println("Region: offset 0x" + Long.toHexString(start) + " (" + start + ")");
        System.out.println("Slots: " + numSlots + " (" + (numSlots * 8) + " bytes)");
        System.out.println("");

        try (RandomAccessFile raf = new RandomAccessFile(pk2Path, "r")) {
            raf.seek(start);
            byte[] data = new byte[numSlots * 8];
            int totalRead = 0;
            while (totalRead < data.length) {
                int r = raf.read(data, totalRead, Math.min(data.length - totalRead, 65536));
                if (r < 0) break;
                totalRead += r;
            }
            data = Arrays.copyOf(data, totalRead);
            int numReadSlots = totalRead / 8;

            int nullCount = 0;
            int nonNullCount = 0;
            List<SlotInfo> nonNullSlots = new ArrayList<>();

            for (int s = 0; s < numReadSlots; s++) {
                int off = s * 8;
                byte[] slot = new byte[8];
                System.arraycopy(data, off, slot, 0, 8);
                long absOffset = start + off;

                boolean isNull = true;
                for (int j = 0; j < 8; j++) {
                    if (slot[j] != NULL_MARKER[j]) { isNull = false; break; }
                }

                if (isNull) {
                    nullCount++;
                } else {
                    nonNullCount++;
                    nonNullSlots.add(new SlotInfo(absOffset, slot));
                }
            }

            System.out.println("Null entries: " + nullCount);
            System.out.println("Non-null entries: " + nonNullCount);
            System.out.println("Total slots examined: " + numReadSlots);
            System.out.println("");

            System.out.println("=== NON-NULL SLOTS (first 50) ===");
            int shown = 0;
            for (SlotInfo si : nonNullSlots) {
                if (shown >= 50) break;
                shown++;
                long abs = si.offset;
                byte[] b = si.bytes;

                // LE uint32 pairs
                int le1 = readLE32(b, 0);
                int le2 = readLE32(b, 4);
                // BE uint32 pairs
                int be1 = readBE32(b, 0);
                int be2 = readBE32(b, 4);
                // Mixed LE/BE
                int leBe1 = readLE32(b, 0);
                int beLe2 = readBE32(b, 4);

                System.out.println("Slot at 0x" + Long.toHexString(abs) + ":");
                System.out.println("  Raw: " + bytesToHex(b));
                System.out.println("  LE32 pair: (0x" + Integer.toHexString(le1) + ", 0x" + Integer.toHexString(le2) + ") = (" + le1 + ", " + le2 + ")");
                System.out.println("  BE32 pair: (0x" + Integer.toHexString(be1) + ", 0x" + Integer.toHexString(be2) + ") = (" + be1 + ", " + be2 + ")");
                System.out.println("  LE first + BE second: (0x" + Integer.toHexString(leBe1) + ", 0x" + Integer.toHexString(beLe2) + ")");
                System.out.println("  As two shorts LE: (0x" + Integer.toHexString(readLE16(b,0)) + ", 0x" + Integer.toHexString(readLE16(b,2)) + ", 0x" + Integer.toHexString(readLE16(b,4)) + ", 0x" + Integer.toHexString(readLE16(b,6)) + ")");
                System.out.println("");
            }

            // Compare non-null slots across archives
            System.out.println("=== CROSS-ARCHIVE COMPARISON OF NON-NULL SLOTS ===");
            String[] archives = {"Data.pk2", "Map.pk2", "Music.pk2", "Particles.pk2"};
            for (String arch : archives) {
                String path = "E:/clientjoymax/Silkroad/" + arch;
                if (!Files.exists(Paths.get(path))) continue;
                try (RandomAccessFile raf2 = new RandomAccessFile(path, "r")) {
                    raf2.seek(start);
                    byte[] cdata = new byte[numReadSlots * 8];
                    raf2.readFully(cdata);
                    int cNonNull = 0;
                    for (int s = 0; s < numReadSlots; s++) {
                        int off = s * 8;
                        boolean isNull = true;
                        for (int j = 0; j < 8; j++) {
                            if (cdata[off + j] != NULL_MARKER[j]) { isNull = false; break; }
                        }
                        if (!isNull) cNonNull++;
                    }
                    System.out.println(arch + ": " + cNonNull + " non-null slots at same offsets");
                }
            }
        }
    }

    static int readLE16(byte[] b, int off) { return (b[off] & 0xFF) | ((b[off+1] & 0xFF) << 8); }
    static int readLE32(byte[] b, int off) {
        return (b[off] & 0xFF) | ((b[off+1] & 0xFF) << 8) | ((b[off+2] & 0xFF) << 16) | ((b[off+3] & 0xFF) << 24);
    }
    static int readBE32(byte[] b, int off) {
        return ((b[off] & 0xFF) << 24) | ((b[off+1] & 0xFF) << 16) | ((b[off+2] & 0xFF) << 8) | (b[off+3] & 0xFF);
    }

    static String bytesToHex(byte[] data) {
        StringBuilder sb = new StringBuilder();
        for (byte b : data) sb.append(String.format("%02x ", b));
        return sb.toString().trim();
    }

    static class SlotInfo {
        long offset; byte[] bytes;
        SlotInfo(long o, byte[] b) { offset = o; bytes = b; }
    }
}
