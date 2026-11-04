import java.io.*;
import java.nio.*;
import java.nio.channels.*;
import java.nio.file.*;
import java.security.*;
import java.util.*;
import java.util.zip.*;

/**
 * Streaming PK2 archive reader for large archives (924MB+).
 * Uses RandomAccessFile with bounded buffers - never loads entire archive.
 */
public class PK2StreamingReader {

    static final String JOYMAX_MAGIC = "JoyMax File Manager!\n";
    static final int HEADER_SIZE = 64; // first 64 bytes are identical across all PK2s

    static class PK2Header {
        byte[] magic = new byte[JOYMAX_MAGIC.length()];
        int constantField; // offset 0x23
        int unknown1, unknown2, unknown3;
        // raw header bytes for reference
        byte[] rawHeader = new byte[HEADER_SIZE];
    }

    static class PK2Entry {
        String name;
        long offset;
        long size;
        long compressedSize;
        int flags;
        boolean isDirectory;
        long fileOffset; // absolute file offset in archive
    }

    static class Stats {
        long peakMemoryKB = 0;
        long startTimeMs = 0;
        long endTimeMs = 0;
        int entriesFound = 0;
        int entriesExtracted = 0;
        int errors = 0;
    }

    public static void main(String[] args) throws Exception {
        if (args.length < 1) {
            System.out.println("Usage: PK2StreamingReader <pk2file> [command] [args...]");
            System.out.println("Commands:");
            System.out.println("  header <pk2file> - Print header info");
            System.out.println("  scan-zlib <pk2file> - Scan for zlib streams (streaming)");
            System.out.println("  scan-names <pk2file> - Scan tail for file name candidates");
            System.out.println("  extract <pk2file> <entryOffset> <entrySize> [outputFile] - Extract entry");
            return;
        }

        String pk2File = args[0];
        String command = args.length > 1 ? args[1] : "header";
        Stats stats = new Stats();
        stats.startTimeMs = System.currentTimeMillis();

        switch (command) {
            case "header":
                printHeader(pk2File, stats);
                break;
            case "scan-zlib":
                scanZlib(pk2File, stats);
                break;
            case "scan-names":
                scanNames(pk2File, stats);
                break;
            case "extract":
                if (args.length < 4) { System.out.println("Usage: PK2StreamingReader <pk2file> extract <offsetHex> <sizeHex> [outputFile]"); return; }
                long offset = Long.decode(args[2]);
                long size = Long.decode(args[3]);
                String outputFile = args.length > 4 ? args[4] : "extracted_entry.bin";
                extractEntry(pk2File, offset, size, outputFile, stats);
                break;
            default:
                System.out.println("Unknown command: " + command);
        }

        stats.endTimeMs = System.currentTimeMillis();
        printStats(stats);
    }

    static void printHeader(String pk2Path, Stats stats) throws Exception {
        try (RandomAccessFile raf = new RandomAccessFile(pk2Path, "r")) {
            PK2Header hdr = new PK2Header();
            byte[] hdrBytes = new byte[HEADER_SIZE];
            raf.seek(0);
            raf.readFully(hdrBytes);
            System.arraycopy(hdrBytes, 0, hdr.rawHeader, 0, HEADER_SIZE);
            System.arraycopy(hdrBytes, 0, hdr.magic, 0, JOYMAX_MAGIC.length());

            boolean magicMatch = true;
            for (int i = 0; i < JOYMAX_MAGIC.length(); i++) {
                if (hdr.magic[i] != (byte) JOYMAX_MAGIC.charAt(i)) { magicMatch = false; break; }
            }

            hdr.constantField = readLE32(hdrBytes, 0x23);
            hdr.unknown1 = readLE32(hdrBytes, 0x27);
            hdr.unknown2 = readLE32(hdrBytes, 0x2B);
            hdr.unknown3 = readLE32(hdrBytes, 0x2F);

            System.out.println("=== PK2 HEADER: " + pk2Path + " ===");
            System.out.println("File size: " + raf.length() + " bytes");
            System.out.println("Magic: " + (magicMatch ? "CONFIRMED" : "NOT FOUND"));
            System.out.println("Magic bytes: " + bytesToHex(hdr.magic));
            System.out.println("Constant field (0x23): 0x" + Integer.toHexString(hdr.constantField));
            System.out.println("Unknown 1 (0x27): 0x" + Integer.toHexString(hdr.unknown1));
            System.out.println("Unknown 2 (0x2B): 0x" + Integer.toHexString(hdr.unknown2));
            System.out.println("Unknown 3 (0x2F): 0x" + Integer.toHexString(hdr.unknown3));
            System.out.println("Full header (64 bytes): " + bytesToHex(hdr.rawHeader));
        }
    }

    static void scanZlib(String pk2Path, Stats stats) throws Exception {
        System.out.println("=== ZLIB STREAM SCAN (streaming): " + pk2Path + " ===");
        long fileSize = new File(pk2Path).length();
        int chunkSize = 1048576; // 1MB
        int zlibCount = 0;

        try (RandomAccessFile raf = new RandomAccessFile(pk2Path, "r")) {
            byte[] chunk = new byte[chunkSize + 16]; // overlap for boundary streams
            for (long pos = 0; pos < fileSize; pos += chunkSize) {
                long remaining = fileSize - pos;
                int readLen = (int) Math.min(chunkSize, remaining);
                raf.seek(pos);
                raf.readFully(chunk, 0, readLen);

                for (int i = 0; i < readLen - 2; i++) {
                    if (chunk[i] == 0x78 && (chunk[i+1] == 0x9C || chunk[i+1] == 0x01 || 
                                             chunk[i+1] == 0xDA || chunk[i+1] == 0x5E)) {
                        long absPos = pos + i;
                        if (zlibCount < 30) {
                            System.out.println("  zlib at 0x" + Long.toHexString(absPos) + 
                                               " (CMF=0x" + Integer.toHexString(chunk[i] & 0xFF) + 
                                               ", FLG=0x" + Integer.toHexString(chunk[i+1] & 0xFF) + ")");
                        }
                        zlibCount++;
                    }
                }
            }
        }
        System.out.println("Total zlib streams: " + zlibCount);
        stats.entriesFound = zlibCount;
    }

    static void scanNames(String pk2Path, Stats stats) throws Exception {
        System.out.println("=== TAIL FILE NAME SCAN (streaming): " + pk2Path + " ===");
        long fileSize = new File(pk2Path).length();
        long tailStart = Math.max(0, fileSize - 65536);
        int tailSize = (int)(fileSize - tailStart);

        byte[] tail = new byte[tailSize];
        try (RandomAccessFile raf = new RandomAccessFile(pk2Path, "r")) {
            raf.seek(tailStart);
            raf.readFully(tail);
        }

        int extCount = 0;
        String[] extensions = {".bmd", ".xx", ".txt", ".xml", ".smc", ".ani", ".eix", 
                               ".epk", ".col", ".npc", ".mob", ".skill", ".item", 
                               ".map", ".gnd", ".att", ".dlg"};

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
                boolean isExt = false;
                for (String ext : extensions) {
                    if (tl.endsWith(ext)) { isExt = true; break; }
                }
                if (sb.length() >= 4 && isExt) {
                    System.out.println("  0x" + Long.toHexString(tailStart + i) + "  " + text);
                    extCount++;
                }
                i = j;
            }
        }
        System.out.println("Total file name candidates: " + extCount);
        stats.entriesFound = extCount;
    }

    static void extractEntry(String pk2Path, long offset, long size, String outputFile, Stats stats) throws Exception {
        System.out.println("=== EXTRACT ENTRY: " + pk2Path + " ===");
        System.out.println("Offset: 0x" + Long.toHexString(offset) + " (" + offset + ")");
        System.out.println("Size: " + size + " bytes");

        try (RandomAccessFile raf = new RandomAccessFile(pk2Path, "r")) {
            if (offset < 0 || offset >= raf.length()) {
                System.out.println("ERROR: Offset 0x" + Long.toHexString(offset) + " out of bounds");
                stats.errors++;
                return;
            }
            if (size <= 0 || size > raf.length() - offset) {
                System.out.println("ERROR: Size " + size + " invalid for offset 0x" + Long.toHexString(offset));
                stats.errors++;
                return;
            }

            raf.seek(offset);
            byte[] entryData = new byte[(int) Math.min(size, 10485760)]; // max 10MB per entry
            int totalRead = 0;
            int toRead;
            while (totalRead < entryData.length) {
                toRead = raf.read(entryData, totalRead, (int) Math.min(entryData.length - totalRead, 65536));
                if (toRead < 0) break;
                totalRead += toRead;
            }

            System.out.println("Read " + totalRead + " bytes from entry");

            // Check if it's zlib compressed
            if (totalRead >= 2 && entryData[0] == 0x78 && 
                (entryData[1] == 0x9C || entryData[1] == 0x01 || 
                 entryData[1] == 0xDA || entryData[1] == 0x5E)) {
                System.out.println("Entry appears zlib-compressed (CMF=0x" + 
                                   Integer.toHexString(entryData[0] & 0xFF) + 
                                   ", FLG=0x" + Integer.toHexString(entryData[1] & 0xFF) + ")");
                // Try to decompress
                try {
                    ByteArrayOutputStream decompressed = new ByteArrayOutputStream();
                    try (InflaterInputStream iis = new InflaterInputStream(
                            new ByteArrayInputStream(entryData, 0, totalRead))) {
                        byte[] dbuf = new byte[65536];
                        int dread;
                        while ((dread = iis.read(dbuf)) > 0) {
                            decompressed.write(dbuf, 0, dread);
                        }
                    }
                    byte[] decData = decompressed.toByteArray();
                    System.out.println("Decompressed to " + decData.length + " bytes");
                    
                    // Write decompressed data
                    String decOutput = outputFile + ".decompressed";
                    try (FileOutputStream fos = new FileOutputStream(decOutput)) {
                        fos.write(decData);
                    }
                    System.out.println("Written decompressed data to: " + decOutput);
                    
                    // Check for known file signatures in decompressed data
                    checkFileSignature(decData, decOutput);
                } catch (Exception e) {
                    System.out.println("Decompression failed: " + e.getMessage());
                }
            } else {
                // Write raw data
                try (FileOutputStream fos = new FileOutputStream(outputFile)) {
                    fos.write(entryData, 0, totalRead);
                }
                System.out.println("Written raw data to: " + outputFile);
                checkFileSignature(entryData, outputFile);
            }
            stats.entriesExtracted++;
        }
    }

    static void checkFileSignature(byte[] data, String outputFile) {
        if (data.length < 4) return;
        String sig = "";
        if (data[0] == 0x4D && data[1] == 0x5A) sig = "PE executable";
        else if (data[0] == 0x89 && data[1] == 0x50 && data[2] == 0x4E && data[3] == 0x47) sig = "PNG image";
        else if (data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF) sig = "JPEG image";
        else if (data[0] == 0x47 && data[1] == 0x49 && data[2] == 0x46) sig = "GIF image";
        else if (data[0] == 0x42 && data[1] == 0x4D) sig = "BMP image";
        else if (data[0] == 0x52 && data[1] == 0x49 && data[2] == 0x46 && data[3] == 0x46) sig = "RIFF/WAV";
        else if (data[0] == 0x4F && data[1] == 0x67 && data[2] == 0x47 && data[3] == 0x53) sig = "OGG media";
        else if (data[0] == 0x50 && data[1] == 0x4B && data[2] == 0x03 && data[3] == 0x04) sig = "ZIP archive";
        else if (data[0] == 0x4A && data[1] == 0x6F && data[2] == 0x79 && data[3] == 0x4D) sig = "PK2 archive";
        
        if (!sig.isEmpty()) {
            System.out.println("  File signature detected: " + sig);
        }
    }

    static int readLE32(byte[] b, int off) {
        return (b[off] & 0xFF) | ((b[off+1] & 0xFF) << 8) | ((b[off+2] & 0xFF) << 16) | ((b[off+3] & 0xFF) << 24);
    }

    static String bytesToHex(byte[] data) {
        StringBuilder sb = new StringBuilder();
        for (byte b : data) sb.append(String.format("%02x ", b));
        return sb.toString().trim();
    }

    static void printStats(Stats stats) {
        long elapsed = stats.endTimeMs - stats.startTimeMs;
        Runtime runtime = Runtime.getRuntime();
        long usedMemKB = (runtime.totalMemory() - runtime.freeMemory()) / 1024;
        System.out.println("");
        System.out.println("=== STATS ===");
        System.out.println("Elapsed: " + elapsed + " ms");
        System.out.println("Heap used: " + usedMemKB + " KB");
        System.out.println("Entries found: " + stats.entriesFound);
        System.out.println("Entries extracted: " + stats.entriesExtracted);
        System.out.println("Errors: " + stats.errors);
    }
}
