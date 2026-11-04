import java.io.*;
import java.nio.file.*;
import java.util.*;

public class LauncherTrace {

    public static void main(String[] args) throws Exception {
        String launcherPath = "E:/clientjoymax/Silkroad/silkroad.exe";
        String clientPath = "E:/clientjoymax/Silkroad/sro_client.exe";
        String workDir = "E:/clientjoymax/Silkroad";

        System.out.println("=== LAUNCHER INVESTIGATION ===");
        System.out.println("Launcher: " + launcherPath);
        System.out.println("Client: " + clientPath);
        System.out.println("Work dir: " + workDir);
        System.out.println("");

        // Analyze launcher PE
        analyzeLauncherPE(launcherPath);

        // Check silkcfg.dat contents
        System.out.println("");
        System.out.println("=== SILKCFG.DAT CONTENTS ===");
        Path cfgPath = Paths.get(workDir, "silkcfg.dat");
        if (Files.exists(cfgPath)) {
            byte[] cfgBytes = Files.readAllBytes(cfgPath);
            System.out.println("Size: " + cfgBytes.length + " bytes");
            System.out.println("Hex: " + bytesToHex(cfgBytes));
            System.out.println("ASCII: " + new String(cfgBytes, java.nio.charset.StandardCharsets.ISO_8859_1));
        } else {
            System.out.println("NOT FOUND");
        }

        // Check dirlist.txt
        System.out.println("");
        System.out.println("=== DIRLIST.TXT CONTENTS ===");
        Path dirlistPath = Paths.get(workDir, "dirlist.txt");
        if (Files.exists(dirlistPath)) {
            byte[] dlBytes = Files.readAllBytes(dirlistPath);
            System.out.println("Size: " + dlBytes.length + " bytes");
            System.out.println("Content: " + new String(dlBytes, java.nio.charset.StandardCharsets.UTF_8));
        } else {
            System.out.println("NOT FOUND");
        }

        // Check Remove.dat
        System.out.println("");
        System.out.println("=== REMOVE.DAT CONTENTS ===");
        Path removePath = Paths.get(workDir, "Remove.dat");
        if (Files.exists(removePath)) {
            byte[] rmBytes = Files.readAllBytes(removePath);
            System.out.println("Size: " + rmBytes.length + " bytes");
            System.out.println("Hex: " + bytesToHex(rmBytes));
            System.out.println("ASCII: " + new String(rmBytes, java.nio.charset.StandardCharsets.ISO_8859_1));
        } else {
            System.out.println("NOT FOUND");
        }

        // Check Setting directory
        System.out.println("");
        System.out.println("=== SETTING DIRECTORY ===");
        Path settingDir = Paths.get(workDir, "Setting");
        if (Files.isDirectory(settingDir)) {
            try (DirectoryStream<Path> stream = Files.newDirectoryStream(settingDir)) {
                for (Path p : stream) {
                    System.out.println("  " + p.getFileName() + " (" + Files.size(p) + " bytes)");
                }
            }
        } else {
            System.out.println("NOT FOUND");
        }

        // Try launching launcher with monitoring
        System.out.println("");
        System.out.println("=== LAUNCHER EXECUTION TEST ===");
        ProcessBuilder pb = new ProcessBuilder(launcherPath);
        pb.directory(new File(workDir));
        pb.redirectErrorStream(true);
        Process proc = pb.start();

        // Read output
        StringBuilder output = new StringBuilder();
        try (BufferedReader reader = new BufferedReader(new InputStreamReader(proc.getInputStream()))) {
            String line;
            while ((line = reader.readLine()) != null) {
                output.append(line).append("\n");
            }
        }

        // Wait with timeout
        boolean finished = proc.waitFor(15, java.util.concurrent.TimeUnit.SECONDS);
        int exitCode = finished ? proc.exitValue() : -1;

        System.out.println("Launcher finished: " + finished);
        System.out.println("Exit code: " + exitCode);
        System.out.println("Output: " + (output.length() > 0 ? output.toString() : "(none)"));

        // Check if client was spawned
        System.out.println("");
        System.out.println("=== CLIENT PROCESS CHECK ===");
        // Use tasklist via ProcessBuilder
        ProcessBuilder tl = new ProcessBuilder("tasklist", "/FI", "IMAGENAME eq sro_client.exe");
        tl.redirectErrorStream(true);
        Process tlProc = tl.start();
        StringBuilder tlOutput = new StringBuilder();
        try (BufferedReader reader = new BufferedReader(new InputStreamReader(tlProc.getInputStream()))) {
            String line;
            while ((line = reader.readLine()) != null) {
                tlOutput.append(line).append("\n");
            }
        }
        tlProc.waitFor();
        System.out.println("tasklist output:");
        System.out.println(tlOutput.toString());

        // Kill any remaining processes
        Runtime.getRuntime().exec("taskkill /F /IM silkroad.exe /T 2>nul");
        Runtime.getRuntime().exec("taskkill /F /IM sro_client.exe /T 2>nul");

        System.out.println("");
        System.out.println("=== CONCLUSION ===");
        System.out.println("Launcher process PID: " + proc.pid());
        System.out.println("Launcher exit code: " + exitCode);
        System.out.println("Client spawned: " + (tlOutput.toString().contains("sro_client.exe") ? "YES" : "NO"));
    }

    static void analyzeLauncherPE(String path) throws Exception {
        byte[] bytes = Files.readAllBytes(Paths.get(path));
        System.out.println("=== LAUNCHER PE ANALYSIS ===");
        System.out.println("Size: " + bytes.length + " bytes");
        System.out.println("SHA256: B5046F3605BE8108ADC5B3D8F27588D54D0CF7AF9D6D3EA24290ADD4D288E8CA");

        int e_lfanew = ((bytes[0x3C] & 0xFF) | ((bytes[0x3D] & 0xFF) << 8) | 
                        ((bytes[0x3E] & 0xFF) << 16) | ((bytes[0x3F] & 0xFF) << 24));
        System.out.println("e_lfanew: 0x" + Integer.toHexString(e_lfanew));

        if (e_lfanew > 0 && e_lfanew < bytes.length - 4) {
            if (bytes[e_lfanew] == 'P' && bytes[e_lfanew+1] == 'E' && bytes[e_lfanew+2] == 0 && bytes[e_lfanew+3] == 0) {
                int coffOffset = e_lfanew + 4;
                short machine = (short) ((bytes[coffOffset] & 0xFF) | ((bytes[coffOffset+1] & 0xFF) << 8));
                short numSections = (short) ((bytes[coffOffset+2] & 0xFF) | ((bytes[coffOffset+3] & 0xFF) << 8));
                int timeDate = ((bytes[coffOffset+8] & 0xFF) | ((bytes[coffOffset+9] & 0xFF) << 8) | 
                               ((bytes[coffOffset+10] & 0xFF) << 16) | ((bytes[coffOffset+11] & 0xFF) << 24));
                short sizeOptHeader = (short) ((bytes[coffOffset+20] & 0xFF) | ((bytes[coffOffset+21] & 0xFF) << 8));
                System.out.println("Machine: 0x" + Integer.toHexString(machine & 0xFFFF) + " (x86)");
                System.out.println("Sections: " + numSections);
                System.out.println("TimeDateStamp: 0x" + Integer.toHexString(timeDate));
                System.out.println("SizeOfOptionalHeader: " + sizeOptHeader);

                int optHeaderOffset = coffOffset + 24;
                short optMagic = (short) ((bytes[optHeaderOffset] & 0xFF) | ((bytes[optHeaderOffset+1] & 0xFF) << 8));
                System.out.println("Optional magic: 0x" + Integer.toHexString(optMagic & 0xFFFF));
            } else {
                System.out.println("Invalid PE signature");
            }
        }

        // Scan for important strings
        System.out.println("");
        System.out.println("=== LAUNCHER STRING SEARCH ===");
        String[] keywords = {"sro_client", "silkroad", ".pk2", "server", "connect", "patch", "update", 
                            "config", "silkcfg", "dirlist", "launcher", "game", "gateway", "agent",
                            "cert", "auth", "login", "ip", "port", "http", "https"};
        for (String kw : keywords) {
            int count = 0;
            int idx = 0;
            while ((idx = indexOf(bytes, kw.getBytes(), idx)) >= 0) {
                count++;
                idx += kw.getBytes().length;
            }
            if (count > 0) {
                System.out.println("  '" + kw + "': " + count + " occurrences");
            }
        }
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

    static String bytesToHex(byte[] data) {
        StringBuilder sb = new StringBuilder();
        for (byte b : data) sb.append(String.format("%02x ", b));
        return sb.toString().trim();
    }
}
