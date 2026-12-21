// Three offline levels. Entirely fictional: the companies, people and every address are invented.
// IP addresses come from the documentation-only ranges (192.0.2.0/24, 198.51.100.0/24, 203.0.113.0/24) and the private 10.x ranges.
// Every authored text line is at most 38 columns so it fits the Cardputer screen without wrapping.
#include "mission_logic.h"

namespace dk {

// ======================================================================================================================
// Level 1: LOST PASSWORD. Hidden files (ls -a) and reading notes.
// ======================================================================================================================
static const CaseFile L1_FILES[] = {
    {"/readme.txt",
     "LEVEL 1 - LOST PASSWORD\n"
     "You inherit an intern's laptop. A\n"
     "vault key is hidden on it somewhere.\n"
     "Find FLAG{...}, then submit it:\n"
     "  flag FLAG{...}\n"
     "goals = your objectives\n"
     "hint  = ask Rizzler (costs points)\n"
     "(All of this is fiction.)", FM_OPEN},
    {"/home/notes.txt",
     "INTERN NOTES\n"
     "- Printer is out of toner again.\n"
     "- I keep the vault key in my hidden\n"
     "  .vault folder. A plain ls skips\n"
     "  dotfiles, so nobody sees it.\n"
     "- Wi-Fi password rotation: Friday", FM_OPEN},
    {"/home/docs/passwords_old.txt",
     "OLD PASSWORDS (all rotated, useless)\n"
     "wifi-guest   sunflower2019\n"
     "printer      admin1234\n"
     "Nothing here works any more.", FM_OPEN},
    {"/home/.vault/readme.md",
     "VAULT KEEPER\n"
     "You found the hidden folder. Good.\n"
     "The key is in key.txt, right here.", FM_OPEN},
    {"/home/.vault/key.txt",
     "VAULT KEY\n"
     "FLAG{dotfiles_are_not_secret}\n"
     "Keep it safe.", FM_OPEN},
};
static const CaseClue L1_CLUES[] = {
    {"Read the intern's notes", "Notes point at a hidden folder", "dotfiles", 1,
     {"Start in /home. What did the intern write down?", "The notes are in /home: notes.txt.", "Type: cd home  then  cat notes.txt"}},
    {"Reveal hidden files with ls -a", "ls -a reveals hidden entries", "ls-a", kEvent,
     {"Some names are invisible to a plain ls.", "A flag after ls shows hidden names: dash a.", "Type: ls -a   (inside /home)"}},
    {"Read the note in the hidden folder", "Opened the hidden vault note", "hidden folder", 3,
     {"Open the hidden folder you just revealed.", "Its name starts with a dot: .vault", "Type: cd .vault  then  cat readme.md"}},
};

// ======================================================================================================================
// Level 2: LOCKED DRAWER. Permissions: ls -l, permission denied, chmod, and what you do not own.
// ======================================================================================================================
static const CaseFile L2_FILES[] = {
    {"/readme.txt",
     "LEVEL 2 - LOCKED DRAWER\n"
     "Payroll needs the Q3 report in\n"
     "/srv/finance, but it says permission\n"
     "denied. Find out who may read what.\n"
     "Fix what is yours. Leave the rest.\n"
     "Submit the release code:\n"
     "  flag FLAG{...}\n"
     "(All of this is fiction.)", FM_OPEN},
    {"/home/guest/ticket.txt",
     "HELP DESK TICKET 5521   OPEN\n"
     "From: guest (you)\n"
     "I cannot open the Q3 report. The\n"
     "backup job changed some modes last\n"
     "night. I am the owner of report.txt.\n"
     "Please help.", FM_OPEN},
    {"/srv/finance/report.txt",
     "Q3 FINANCE REPORT (confidential)\n"
     "Revenue up 4 percent. Costs flat.\n"
     "Release: FLAG{chmod_is_your_friend}", FM_LOCKED},
    {"/srv/finance/audit.log",
     "FS AUDIT LOG (excerpt)\n"
     "02:00 backup-job set mode 000 on\n"
     "      report.txt (owner guest)\n"
     "02:00 backup-job set mode 000 on\n"
     "      /srv/payroll/salaries.csv\n"
     "      (owner root)\n"
     "03:10 guest read report.txt\n"
     "      result: permission denied", FM_OPEN},
    {"/srv/payroll/salaries.csv",
     "NAME,PAY\n"
     "(demo data, nothing real)", FM_ROOT},
};
static const CaseClue L2_CLUES[] = {
    {"Read the help-desk ticket", "Ticket: you own report.txt", "owner of report", 1,
     {"A ticket may explain it. Look in your home.", "It is ticket.txt in /home/guest.", "Type: cd home/guest  then  cat ticket.txt"}},
    {"List files with their modes", "ls -l shows who may read what", "ls-l", kEvent,
     {"A long listing shows the modes.", "ls takes a dash l option.", "Type: ls -l   (try it in /srv/finance)"}},
    {"Hit permission denied once", "Saw permission denied", "denied", kEvent,
     {"Try opening the report and read the answer.", "cat report.txt inside /srv/finance.", "Type: cd /srv/finance  then  cat report.txt"}},
    {"Make report.txt readable", "chmod made report.txt readable", "chmod:/srv/finance/report.txt", kEvent,
     {"You own that file, so you may change it.", "chmod +r gives the owner read access.", "Type: chmod +r report.txt"}},
};

// ======================================================================================================================
// Level 3: NIGHT SHIFT. A data leak at Dockside Freight: logs, mail, a hidden locked file, then a debrief quiz.
// ======================================================================================================================
static const CaseFile L3_FILES[] = {
    /*0*/ {"/readme.txt",
          "DOCKSIDE FREIGHT - NIGHT SHIFT\n"
          "It is 03:05. You are on call.\n"
          "3.1 GB left the network tonight.\n"
          "Work the evidence (goals shows it).\n"
          "The endpoint report holds a locked\n"
          "file with the flag: flag FLAG{...}\n"
          "A debrief quiz then earns a bonus.\n"
          "(All of this is fiction.)", FM_OPEN},
    /*1*/ {"/alerts/alert_0251.txt",
          "SIEM ALERT 0251    severity HIGH\n"
          "raised   02:51\n"
          "host     fs02 (file server)\n"
          "user     mara.lin\n"
          "event    3.1 GB outbound upload\n"
          "dest     203.0.113.50 (unknown)\n"
          "usual    fs02 sends < 50 MB a night\n"
          "status   OPEN - needs an analyst", FM_OPEN},
    /*2*/ {"/logs/vpn.log",
          "VPN GATEWAY - last 24 h (excerpt)\n"
          "08:20 tomas.vega ok 10.9.0.9\n"
          "      mfa=ok\n"
          "17:58 priya.nair ok 10.9.0.21\n"
          "      mfa=ok\n"
          "23:10 priya.nair ok 192.0.2.77\n"
          "      geo=Lisbon mfa=ok (travel)\n"
          "01:58 mara.lin   ok 203.0.113.50\n"
          "      geo=outside-region\n"
          "      mfa=legacy-skip\n"
          "02:01 mara.lin   session 10.9.0.14", FM_OPEN},
    /*3*/ {"/logs/auth.log",
          "EDGE FIREWALL - ssh (excerpt)\n"
          "00:14 ssh fail root   198.51.100.23\n"
          "00:14 ssh fail admin  198.51.100.23\n"
          "00:15 ssh fail oracle 198.51.100.23\n"
          "      ... 212 more, same source\n"
          "00:41 fw BLOCKED 198.51.100.23\n"
          "no successful login from this IP", FM_OPEN},
    /*4*/ {"/logs/scan.log",
          "INTERNAL SCANNER (source 10.0.4.77)\n"
          "02:05 scan of 10.0.9.0/24 started\n"
          "02:19 scan finished\n"
          "      0 exploits run, 0 changes", FM_OPEN},
    /*5*/ {"/logs/fileserver.log",
          "FS02 ACCESS LOG (excerpt)\n"
          "02:21 mara.lin login 10.9.0.14\n"
          "02:24 mara.lin read  /finance/*\n"
          "02:33 mara.lin create fin_export.7z\n"
          "      size 3.1 GB\n"
          "02:47 fs02 -> 203.0.113.50 upload\n"
          "      fin_export.7z complete\n"
          "02:51 alert 0251 raised", FM_OPEN},
    /*6*/ {"/endpoint/mara_pc.txt",
          "EDR REPORT - host MARA-PC\n"
          "17:41 process invoice_88213.pdf.exe\n"
          "      parent: unzip   user: mara.lin\n"
          "17:42 task created: SyncHelper\n"
          "      runs at logon, hidden window\n"
          "17:43 browser saved logins read\n"
          "01:55 SyncHelper calls out to\n"
          "      203.0.113.50:443\n"
          "02:50 EDR froze its state in the\n"
          "      hidden file .syncstate\n"
          "      (forensic hold: mode 000)", FM_OPEN},
    /*7*/ {"/notes/change_log.txt",
          "IT CHANGE LOG\n"
          "CHG-4410 patch week      done\n"
          "CHG-4412 vulnerability scan\n"
          "         02:00-02:30 tonight\n"
          "         from 10.0.4.77 (T. Vega)\n"
          "         APPROVED\n"
          "CHG-4415 printer firmware  later", FM_OPEN},
    /*8*/ {"/notes/travel.txt",
          "TRAVEL NOTICES\n"
          "P. Nair, Finance Director:\n"
          "  in Lisbon until Sunday.\n"
          "  VPN from abroad is expected\n"
          "  and MFA is required.", FM_OPEN},
    /*9*/ {"/endpoint/.syncstate",
          "SYNCHELPER STATE (EDR copy)\n"
          "key   FLAG{typo_squat_night_shift}\n"
          "stage      fin_export.7z\n"
          "dest       203.0.113.50", FM_LOCKED},
};


static const CaseMsg L3_MSGS[] = {
    /*0*/ {"billing@dockside-frieght.com", "17:41", "OVERDUE: Invoice 88213",
           "To: mara.lin\n"
           "Dear Mara,\n"
           "Payment is overdue. Open the\n"
           "attached invoice_88213.zip now\n"
           "to avoid late fees.\n"
           "Attach: invoice_88213.zip\n"
           "Regards, Billing"},
    /*1*/ {"mara.lin", "17:44", "invoice zip - is this normal?",
           "To: helpdesk\n"
           "Hi! I opened the invoice and a\n"
           "black window flashed, then\n"
           "nothing. Is that normal?\n"
           "Thanks, Mara (Accounts Payable)"},
    /*2*/ {"tomas.vega", "22:30", "Scan tonight (CHG-4412)",
           "To: soc\n"
           "FYI I'm scanning the finance\n"
           "subnet 02:00-02:30. Expect noise\n"
           "from my box. Ticket CHG-4412."},
    /*3*/ {"priya.nair", "23:02", "Landed in Lisbon",
           "To: soc\n"
           "Hotel Wi-Fi is awful so I'll use\n"
           "the VPN tonight. Don't panic if\n"
           "you see it. MFA is on my phone."},
    /*4*/ {"soc-lead", "03:04", "Need a call by sunrise",
           "To: on-call analyst\n"
           "Thanks for taking this. I need:\n"
           "how, whose account, where the\n"
           "data went, and the first move.\n"
           "Don't touch prod yet."},
};

static const CaseClue L3_CLUES[] = {
    {"Read the SIEM alert", "Alert: 3.1 GB left for 203.0.113.50", "3.1 gb outbound", 1,
     {"Start with the alert in /alerts.", "It is alert_0251.txt in /alerts.", "Type: cat alerts/alert_0251.txt"}},
    {"Read the fake billing mail", "Fake billing mail, typo'd domain", "billing@dockside-frieght.com", -1,
     {"What landed in Mara's mail before the incident?", "It is message 1.", "Type: msg 1"}},
    {"Read Mara's note to the helpdesk", "Mara opened the invoice zip", "opened the invoice", -2,
     {"Did anyone report something odd?", "It is message 2, from mara.lin.", "Type: msg 2"}},
    {"Read the endpoint report", "Hidden task SyncHelper on MARA-PC", "synchelper", 6,
     {"The endpoint report for Mara's PC tells a story.", "It is /endpoint/mara_pc.txt.", "Type: cat endpoint/mara_pc.txt"}},
    {"Check the VPN log", "VPN login as mara.lin from abroad", "mfa=legacy-skip", 2,
     {"Who came in through the VPN at an odd hour?", "The VPN log is /logs/vpn.log.", "Type: cat logs/vpn.log"}},
    {"Check the file server log", "fin_export.7z built, then uploaded", "fin_export.7z", 5,
     {"What did the file server do around 02:30?", "The log is /logs/fileserver.log.", "Type: cat logs/fileserver.log"}},
};
static const CaseQuestion L3_QS[] = {
    {"How did the attacker get in?",
     {"Guessing SSH passwords", "Phishing mail + hidden program", "Priya's travel VPN login", "The approved internal scan"},
     1,
     "Mara ran the fake invoice at 17:41. It stole her logins and added a hidden task. The SSH guessing was blocked."},
    {"Whose account was abused?",
     {"priya.nair", "tomas.vega", "mara.lin", "svc-backup"},
     2,
     "The VPN and file server both show mara.lin from an outside IP. Priya's login had MFA and a travel notice."},
    {"Where did the data go?",
     {"198.51.100.23", "10.0.4.77", "192.0.2.77", "203.0.113.50"},
     3,
     "fs02 uploaded fin_export.7z to 203.0.113.50, the same address that logged in to the VPN as mara.lin."},
    {"What do you do FIRST?",
     {"Cut Mara's access, block the IP", "Wipe the file server", "Just delete the phishing mail", "Wait for the 03:30 backup"},
     0,
     "Stop the leak first: end the attacker's access, then investigate. Wiping or waiting destroys evidence or gives them time."},
};


static const CaseData LEVELS[kLevelCount] = {
    {"lvl1", "Lost Password", "Intern laptop", "Find the hidden key", "hidden files: ls -a", "about 3 min",
     "LEVEL 1 - LOST PASSWORD\n"
     "An intern left. A vault key is\n"
     "hidden somewhere on the laptop.\n"
     "Look around, read, find the flag.\n"
     "flag FLAG{...} submits it.\n"
     "Everything here is fiction.",
     "rookie", "FLAG{dotfiles_are_not_secret}",
     {"The key sits where the vault keeper said.", "Look for key.txt inside the .vault folder.", "Type: cat key.txt  then  flag FLAG{...} with what you read"},
     L1_FILES, (int)(sizeof L1_FILES / sizeof L1_FILES[0]), nullptr, 0, L1_CLUES, (int)(sizeof L1_CLUES / sizeof L1_CLUES[0]), nullptr, 0,
     50, 36, 14, 0, 150000, 480000},
    {"lvl2", "Locked Drawer", "File server fs-lab", "Fix a locked file", "permissions: ls -l, chmod", "about 4 min",
     "LEVEL 2 - LOCKED DRAWER\n"
     "A report is locked by file\n"
     "permissions. Learn who may read\n"
     "what, fix only what is yours, and\n"
     "bring back the release code.\n"
     "Everything here is fiction.",
     "guest", "FLAG{chmod_is_your_friend}",
     {"Once report.txt is readable, read it.", "cat report.txt shows the release code.", "Type: cat report.txt  then  flag FLAG{...} with the code"},
     L2_FILES, (int)(sizeof L2_FILES / sizeof L2_FILES[0]), nullptr, 0, L2_CLUES, (int)(sizeof L2_CLUES / sizeof L2_CLUES[0]), nullptr, 0,
     44, 36, 20, 0, 180000, 540000},
    {"lvl3", "Night Shift", "Dockside Freight", "Trace a data leak", "logs, mail, hidden locked file", "about 6 min",
     "LEVEL 3 - NIGHT SHIFT\n"
     "03:05. You're the on-call analyst.\n"
     "3.1 GB left the network tonight.\n"
     "Work the evidence, then recover the\n"
     "locked flag from the endpoint report.\n"
     "Then a short debrief earns a bonus.\n"
     "Everything here is fiction.",
     "analyst", "FLAG{typo_squat_night_shift}",
     {"The endpoint report mentions a held file.", "It is hidden and locked: ls -a, then chmod +r.", "In /endpoint: chmod +r .syncstate  then  cat .syncstate"},
     L3_FILES, (int)(sizeof L3_FILES / sizeof L3_FILES[0]), L3_MSGS, (int)(sizeof L3_MSGS / sizeof L3_MSGS[0]), L3_CLUES,
     (int)(sizeof L3_CLUES / sizeof L3_CLUES[0]), L3_QS, (int)(sizeof L3_QS / sizeof L3_QS[0]),
     40, 24, 12, 6, 300000, 720000},
};

const CaseData &level(int i) { return LEVELS[i < 0 ? 0 : i >= kLevelCount ? kLevelCount - 1 : i]; }

}  // namespace dk
