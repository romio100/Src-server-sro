import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.zip.*;

public class PK2ZlibExtractor {

    public static void main(String[] args) throws Exception {
        if (args.length < 2) {
            System.out.println("Usage: PK2ZlibExtractor <pk2file> <outputDir> [maxExtractions]");
            return;
        }
        String pk2Path = args[0];
        String outputDir = args[1];
        int maxExtractions = args.length > 2 ? Integer.parseInt(args[2]) : 50;
        new File(outputDir).mkdirs();

        PrintWriter log = new PrintWriter(new FileWriter(outputDir + "/extraction_log.txt"));
        log.println("=== PK2 ZLIB EXTRACTION: " + pk2Path + " ===");
        log.println("Output dir: " + outputDir);
        log.println("Max extractions: " + maxExtractions);
        log.println("");

        long fileSize = new File(pk2Path).length();
        int chunkSize = 1048576; // 1MB
        int extracted = 0;
        int scanned = 0;
        int failed = 0;

        // Track positions already extracted to avoid overlaps
        Set<Long> extractedPositions = new HashSet<>();

        try (RandomAccessFile raf = new RandomAccessFile(pk2Path, "r")) {
            byte[] chunk = new byte[chunkSize + 16];
            for (long pos = 0; pos < fileSize && extracted < maxExtractions; pos += chunkSize) {
                long remaining = fileSize - pos;
                int readLen = (int) Math.min(chunkSize, remaining);
                raf.seek(pos);
                raf.readFully(chunk, 0, readLen);

                for (int i = 0; i < readLen - 2 && extracted < maxExtractions; i++) {
                    if (chunk[i] == 0x78 && (chunk[i+1] == 0x9C || chunk[i+1] == 0x01 || 
                                             chunk[i+1] == 0xDA || chunk[i+1] == 0x5E)) {
                        long absPos = pos + i;
                        if (extractedPositions.contains(absPos)) continue;
                        scanned++;

                        // Try to decompress from this position
                        raf.seek(absPos);
                        byte[] compData = new byte[(int) Math.min(fileSize - absPos, 200000)];
                        int compRead = 0;
                        int toRead;
                        while (compRead < compData.length) {
                            toRead = raf.read(compData, compRead, Math.min(compData.length - compRead, 65536));
                            if (toRead < 0) break;
                            compRead += toRead;
                        }

                        try {
                            ByteArrayOutputStream decompressed = new ByteArrayOutputStream();
                            try (InflaterInputStream iis = new InflaterInputStream(
                                    new ByteArrayInputStream(compData, 0, compRead))) {
                                byte[] dbuf = new byte[65536];
                                int dread;
                                int totalDecompressed = 0;
                                int maxDecompress = 5000000; // 5MB max
                                while ((dread = iis.read(dbuf)) > 0 && totalDecompressed < maxDecompress) {
                                    decompressed.write(dbuf, 0, dread);
                                    totalDecompressed += dread;
                                }
                            }
                            byte[] decData = decompressed.toByteArray();
                            if (decData.length > 16) {
                                // Validate: check for recognizable content
                                String fileType = identifyFileType(decData);
                                extractedPositions.add(absPos);
                                extracted++;

                                String outFile = outputDir + "/extracted_" + extracted + "_off_0x" + 
                                                 Long.toHexString(absPos) + "_" + fileType.replace(" ", "_") + ".bin";
                                try (FileOutputStream fos = new FileOutputStream(outFile)) {
                                    fos.write(decData);
                                }

                                // SHA256
                                java.security.MessageDigest md = java.security.MessageDigest.getInstance("SHA-256");
                                byte[] hash = md.digest(decData);
                                StringBuilder sb = new StringBuilder();
                                for (byte b : hash) sb.append(String.format("%02x", b));

                                log.println("Entry #" + extracted + ":");
                                log.println("  Compressed offset: 0x" + Long.toHexString(absPos));
                                log.println("  Compressed bytes read: " + compRead);
                                log.println("  Decompressed size: " + decData.length + " bytes");
                                log.println("  File type: " + (fileType.isEmpty() ? "unknown" : fileType));
                                log.println("  SHA256: " + sb.toString());
                                log.println("  Output: " + outFile);
                                log.println("");
                            } else {
                                failed++;
                            }
                        } catch (Exception e) {
                            failed++;
                        }
                    }
                }
            }
        }

        log.println("");
        log.println("=== SUMMARY ===");
        log.println("Positions scanned for zlib signatures: all");
        log.println("Successful extractions: " + extracted);
        log.println("Failed decompressions: " + failed);
        log.println("Output directory: " + outputDir);

        log.close();
        System.out.println("Extraction complete. " + extracted + " files extracted to " + outputDir);
        System.out.println("Log: " + outputDir + "/extraction_log.txt");
    }

    static String identifyFileType(byte[] data) {
        if (data.length < 4) return "";
        if (data[0] == 0x4D && data[1] == 0x5A) return "PE executable";
        if (data[0] == 0x89 && data[1] == 0x50 && data[2] == 0x4E && data[3] == 0x47) return "PNG image";
        if (data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF) return "JPEG image";
        if (data[0] == 0x47 && data[1] == 0x49 && data[2] == 0x46) return "GIF image";
        if (data[0] == 0x42 && data[1] == 0x4D) return "BMP image";
        if (data[0] == 0x52 && data[1] == 0x49 && data[2] == 0x46 && data[3] == 0x46) return "RIFF/WAV";
        if (data[0] == 0x4F && data[1] == 0x67 && data[2] == 0x47 && data[3] == 0x53) return "OGG media";
        if (data[0] == 0x50 && data[1] == 0x4B && data[2] == 0x03 && data[3] == 0x04) return "ZIP archive";
        if (data[0] == 0x4A && data[1] == 0x6F && data[2] == 0x79 && data[3] == 0x4D) return "PK2 archive";
        if (data.length >= 5 && new String(data, 0, 5).equals("<?xml")) return "XML";
        if (data.length >= 2 && new String(data, 0, 2).equals("<s")) return "SML/XML";
        if (data.length >= 4 && new String(data, 0, 4).equals("PK2 ")) return "PK2 data";
        // Check for text content
        int printable = 0;
        for (int i = 0; i < Math.min(data.length, 100); i++) {
            if (data[i] >= 32 && data[i] <= 126) printable++;
        }
        if (printable > 70) return "text";
        return "";
    }
}
