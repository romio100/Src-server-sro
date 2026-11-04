# Mission 5 T1 - Actual observation: sro_client.exe cold launch
Executed: 2026-11-04 17:25:33
Client: E:\clientjoymax\Silkroad\sro_client.exe

## Baseline (before launch)
sro_client.exe running before launch: False
TCP listening/established lines before launch: 76

## Launch
Launched sro_client.exe PID=4848 at 17:25:34

## Observation (12 s after launch)
sro_client.exe still running, PID=4848
### Loaded modules
  E:\clientjoymax\Silkroad\sro_client.exe
  C:\WINDOWS\SYSTEM32\ntdll.dll
  C:\WINDOWS\System32\wow64.dll
  C:\WINDOWS\System32\wow64win.dll
  C:\WINDOWS\System32\wow64cpu.dll
Module count: 5

## TCP connections (after launch)
TCP lines after launch: 87
    TCP    0.0.0.0:80             0.0.0.0:0              LISTENING       4
    TCP    0.0.0.0:135            0.0.0.0:0              LISTENING       528
    TCP    0.0.0.0:445            0.0.0.0:0              LISTENING       4
    TCP    0.0.0.0:801            0.0.0.0:0              LISTENING       4
    TCP    0.0.0.0:803            0.0.0.0:0              LISTENING       4
    TCP    0.0.0.0:5040           0.0.0.0:0              LISTENING       4856
    TCP    0.0.0.0:5357           0.0.0.0:0              LISTENING       4
    TCP    0.0.0.0:49664          0.0.0.0:0              LISTENING       688
    TCP    0.0.0.0:49665          0.0.0.0:0              LISTENING       600
    TCP    0.0.0.0:49666          0.0.0.0:0              LISTENING       1388
    TCP    0.0.0.0:49667          0.0.0.0:0              LISTENING       1904
    TCP    0.0.0.0:49668          0.0.0.0:0              LISTENING       3112
    TCP    0.0.0.0:54827          0.0.0.0:0              LISTENING       7076
    TCP    0.0.0.0:60163          0.0.0.0:0              LISTENING       672
    TCP    26.128.142.166:139     0.0.0.0:0              LISTENING       4
    TCP    26.128.142.166:49244   192.168.1.1:53         SYN_SENT        2456
    TCP    26.128.142.166:50483   192.168.1.1:53         SYN_SENT        2456
    TCP    26.128.142.166:50966   192.168.1.1:53         SYN_SENT        2456
    TCP    26.128.142.166:51262   192.168.1.1:53         SYN_SENT        2456
    TCP    26.128.142.166:56985   192.168.1.1:53         SYN_SENT        2456
    TCP    26.128.142.166:64092   192.168.1.1:53         SYN_SENT        2456
    TCP    127.0.0.1:49374        0.0.0.0:0              LISTENING       7944
    TCP    127.0.0.1:49374        127.0.0.1:55981        ESTABLISHED     7944
    TCP    127.0.0.1:49374        127.0.0.1:55982        ESTABLISHED     7944
    TCP    127.0.0.1:49374        127.0.0.1:58564        TIME_WAIT       0
    TCP    127.0.0.1:49374        127.0.0.1:60123        ESTABLISHED     7944
    TCP    127.0.0.1:49374        127.0.0.1:60184        TIME_WAIT       0
    TCP    127.0.0.1:49374        127.0.0.1:60189        TIME_WAIT       0
    TCP    127.0.0.1:49374        127.0.0.1:60190        TIME_WAIT       0
    TCP    127.0.0.1:49374        127.0.0.1:60194        TIME_WAIT       0
    TCP    127.0.0.1:49374        127.0.0.1:60196        TIME_WAIT       0
    TCP    127.0.0.1:49374        127.0.0.1:60199        TIME_WAIT       0
    TCP    127.0.0.1:49374        127.0.0.1:60206        TIME_WAIT       0
    TCP    127.0.0.1:49374        127.0.0.1:60207        TIME_WAIT       0
    TCP    127.0.0.1:49374        127.0.0.1:60208        TIME_WAIT       0
    TCP    127.0.0.1:49374        127.0.0.1:60214        TIME_WAIT       0
    TCP    127.0.0.1:49374        127.0.0.1:60215        TIME_WAIT       0
    TCP    127.0.0.1:49374        127.0.0.1:60216        TIME_WAIT       0
    TCP    127.0.0.1:49374        127.0.0.1:60221        ESTABLISHED     7944
    TCP    127.0.0.1:55980        0.0.0.0:0              LISTENING       8296
    TCP    127.0.0.1:55981        127.0.0.1:49374        ESTABLISHED     8296
    TCP    127.0.0.1:55982        127.0.0.1:49374        ESTABLISHED     8296
    TCP    127.0.0.1:60123        127.0.0.1:49374        ESTABLISHED     11096
    TCP    127.0.0.1:60221        127.0.0.1:49374        ESTABLISHED     11096
    TCP    192.168.1.6:139        0.0.0.0:0              LISTENING       4
    TCP    192.168.1.6:49437      172.65.90.22:443       ESTABLISHED     7944
    TCP    192.168.1.6:50063      104.18.39.21:443       ESTABLISHED     7452
    TCP    192.168.1.6:50099      172.65.90.20:443       ESTABLISHED     7944
    TCP    192.168.1.6:52592      192.168.1.1:53         SYN_SENT        2456
    TCP    192.168.1.6:53732      192.168.1.1:53         SYN_SENT        2456
    TCP    192.168.1.6:54762      104.18.32.47:443       TIME_WAIT       0
    TCP    192.168.1.6:54763      172.64.148.235:443     ESTABLISHED     7452
    TCP    192.168.1.6:54769      172.64.148.235:443     ESTABLISHED     7452
    TCP    192.168.1.6:57085      98.66.133.185:443      ESTABLISHED     972
    TCP    192.168.1.6:58266      172.65.90.20:443       CLOSE_WAIT      11096
    TCP    192.168.1.6:58267      172.65.90.20:443       CLOSE_WAIT      11096
    TCP    192.168.1.6:58539      172.64.148.235:443     ESTABLISHED     7452
    TCP    192.168.1.6:58558      48.209.109.58:443      TIME_WAIT       0
    TCP    192.168.1.6:59312      66.102.1.188:5228      ESTABLISHED     7452
    TCP    192.168.1.6:60182      20.190.181.3:443       TIME_WAIT       0
    TCP    192.168.1.6:60183      4.150.223.103:443      ESTABLISHED     10688
    TCP    192.168.1.6:60186      34.160.81.0:443        TIME_WAIT       0
    TCP    192.168.1.6:60187      104.18.32.47:443       TIME_WAIT       0
    TCP    192.168.1.6:60188      104.18.32.47:443       TIME_WAIT       0
    TCP    192.168.1.6:60197      150.171.109.161:443    TIME_WAIT       0
    TCP    192.168.1.6:60198      48.211.4.16:443        TIME_WAIT       0
    TCP    192.168.1.6:60204      104.18.32.47:443       ESTABLISHED     7452
    TCP    192.168.1.6:60212      172.66.173.149:443     ESTABLISHED     7944
    TCP    192.168.1.6:60217      23.11.41.157:80        ESTABLISHED     3892
    TCP    192.168.1.6:60610      192.168.1.1:53         SYN_SENT        2456
    TCP    192.168.1.6:61204      192.168.1.1:53         SYN_SENT        2456
    TCP    192.168.1.6:61574      104.18.39.21:443       ESTABLISHED     7452
    TCP    192.168.1.6:61743      95.101.35.81:80        TIME_WAIT       0
    TCP    192.168.1.6:62218      104.18.39.21:443       ESTABLISHED     7452
    TCP    [::]:80                [::]:0                 LISTENING       4
    TCP    [::]:135               [::]:0                 LISTENING       528
    TCP    [::]:445               [::]:0                 LISTENING       4
    TCP    [::]:801               [::]:0                 LISTENING       4
    TCP    [::]:803               [::]:0                 LISTENING       4
    TCP    [::]:5357              [::]:0                 LISTENING       4
    TCP    [::]:49664             [::]:0                 LISTENING       688
    TCP    [::]:49665             [::]:0                 LISTENING       600
    TCP    [::]:49666             [::]:0                 LISTENING       1388
    TCP    [::]:49667             [::]:0                 LISTENING       1904
    TCP    [::]:49668             [::]:0                 LISTENING       3112
    TCP    [::]:54827             [::]:0                 LISTENING       7076
    TCP    [::]:60163             [::]:0                 LISTENING       672

## Termination
Terminated sro_client.exe PID=4848

## Result (honest, unembellished)
Completed at 2026-11-04 17:25:50. Duration: 00:16
No client files were modified. No claims made about login/gateway/world-entry (not reachable without a server).

### Interpretation notes
- Module list shows which DLLs the client loads at startup.
- TCP connections show whether sro_client.exe attempts any outbound connection at startup.
- If the process exited quickly, the client likely requires a server or a graphical environment that is unavailable here.
