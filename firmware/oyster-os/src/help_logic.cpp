#include "help_logic.h"

#include <algorithm>

#include "textutil.h"

namespace dk {

struct Topic {
  const char *keys;  // space separated, lower case; a question word that starts with a key (4+ letters) or equals it matches. The FIRST key counts double.
  const char *answer;
};

// Everything here is written by hand and fixed at build time. Nothing is generated, fetched or guessed, so the helper never invents an answer.
// Answers explain how flags work but must never contain a real flag (tests enforce that).
static const Topic TOPICS[] = {
    // ---- the game -------------------------------------------------------------------------------------------------------------------
    {"flag flags submit capture format braces", "Submit a flag in the level terminal: flag FLAG{...}. It must match exactly, braces included. Wrong tries cost nothing."},
    {"hidden dotfile dotfiles dot ls-a invisible", "Names that start with a dot are hidden from a plain ls. ls -a shows them. Try it in every folder."},
    {"permission permissions mode modes rwx ls-l owner", "ls -l shows modes. -rw-r--r-- can be read. ---------- cannot be read by anyone. The owner column says whose file it is."},
    {"chmod readable denied unreadable access", "chmod +r file lets you read a file YOU own. If root owns it, chmod is refused, and that is on purpose. Leave it alone."},
    {"commands command terminal shell syntax", "In a level: ls (-a hidden, -l modes), cd, cat, grep, pwd, chmod +r, goals, hint, flag. Type help in the terminal for the list. Tab completes names."},
    {"cat grep read search find open", "cat file prints a file. grep word searches every readable file. Numbers from ls work: cat 3. Tab completes names."},
    {"cd pwd folder directory navigate path", "cd name enters a folder, cd .. goes up, cd alone goes to the top, pwd shows where you are. The prompt also shows the folder."},
    {"tab complete completion history recall arrow", "Tab completes file and command names. Fn+; and Fn+. recall earlier commands. Both save a lot of typing on this keyboard."},
    {"goals objectives objective progress todo", "Type goals in the terminal to see the level's objectives and which are done. Finishing them adds points before you capture the flag."},
    {"score points rank penalty speed stars", "A level is worth 100: flag, objectives, speed, and a debrief on level 3. Each hint costs 5 (three are charged). S 90+, A 75+, B 55+."},
    {"unlock unlocked locked levels next replay", "Capture a level's flag to unlock the next. Replaying earns points only if you beat your best score."},
    {"debrief quiz bonus questions submit", "After the level 3 flag, the debrief is 4 questions worth 6 bonus points each. Answer with submit in the terminal. You can retry."},
    {"restart retry again stuck-level", "Open the level and choose Restart level. It resets that level's progress and timer, and keeps your best score."},
    {"save saved saves progress persist reboot power", "Points, unlocks and your place in a level save on the device automatically and survive power off. Settings > Reset progress clears them."},
    {"controls keys move navigate esc opt home", "Move ; . , /   Select Enter   Back Esc   Home Opt. In the terminal Tab completes names and Fn+; Fn+. recalls commands."},
    {"rizzler ghost pet cat sidekick", "Rizzler lives on the home screen. R opens her panel. In a level, the hint command is her asking for you."},
    {"led light lights glow rgb celebrate celebration", "A win plays a colour show on the RGB LED if the board has one. Settings > Victory lights turns it on or off and tests it."},
    {"sound volume beep mute jingle speaker", "Settings > Sound and Volume. The victory jingle follows the sound setting."},
    {"sd microsd card notes storage flash", "Notes go to the microSD card if one is inserted, otherwise internal flash. Settings > Storage retries the card."},
    {"focus timer pomodoro stopwatch break", "Focus has a timer and a stopwatch. They keep running on other screens and Rizzler announces the end."},
    {"tools survey tracker music device-info", "Tools: Wi-Fi survey (only listens, joins nothing), connectivity check, device info and a music tracker. None needs an account."},
    {"sleep dim dark screen brightness", "The screen dims after a while (Settings > Screen dim) and any key wakes it. Brightness is in Settings too."},
    {"battery charge charging power usb-c", "Charge over USB-C. The battery percentage is in the home header. Lower brightness and a shorter screen dim save power."},
    {"offline wifi wi-fi network internet online data cloud account laptop connect pair", "This deck runs fully on its own: no Wi-Fi, mobile data, laptop, pairing or account. The Wi-Fi survey only listens, and the connectivity check is optional."},
    {"ai chatgpt llm smart intelligent human robot real", "I am not an AI. I am a fixed list of short answers stored on this deck, so I never guess. If I do not know, I say so."},
    // ---- cyber basics ---------------------------------------------------------------------------------------------------------------
    {"ctf capture challenge competition puzzle", "CTF means capture the flag: legal puzzles where you find a hidden string (the flag) by thinking like an attacker. It is the best way to learn security by doing."},
    {"ethics legal ethical authorized permission pentest hacking", "Only test systems you own or have written permission to test. The levels on this deck are simulated, so nothing real can be harmed."},
    {"password passwords passphrase strong", "Use long, unique passphrases: four or more random words beat a short tricky one. Never reuse a password across sites."},
    {"manager vault keepass bitwarden", "A password manager creates and remembers a different strong password for every site. You only remember one strong passphrase."},
    {"2fa mfa two-step authenticator login verification", "Turn on two-step login. Authenticator apps beat text messages, and hardware keys or passkeys beat both."},
    {"passkey passkeys fido webauthn", "A passkey replaces the password with a key pair on your device. There is nothing to type or steal, and it only works on the real site."},
    {"phishing phish email scam suspicious attachment link smishing", "Check the sender's real domain, never open surprise attachments, report it. Urgency and threats are warning signs. Lookalike domains are a classic trick."},
    {"social engineering pretexting impersonation vishing manipulation", "Social engineering tricks people instead of machines: a fake boss, a fake helpdesk call, urgency. Verify through a channel you already trust before acting."},
    {"typosquat typosquatting lookalike homoglyph domain spoof", "A typosquat domain differs by one letter, like rn for m. Read the address letter by letter, or use a bookmark instead of clicking."},
    {"malware virus worm trojan spyware", "Malware is hostile software. A virus attaches to files, a worm spreads by itself, a trojan pretends to be useful. Keep software updated and install from trusted sources."},
    {"ransomware ransom encrypts extortion", "Ransomware locks your files and demands payment. Offline backups are the real defence, plus updates and caution with attachments."},
    {"keylogger stalkerware spyware tracking", "A keylogger records what you type. Signs: odd battery drain or apps you did not install. Update, scan, and change passwords from a clean device."},
    {"botnet ddos dos flood", "A botnet is many infected devices controlled together. A DDoS uses them to flood a site so real users cannot get in."},
    {"firewall filter packet", "A firewall allows or blocks network traffic by rules. It is one layer of defence, not a replacement for updates and good habits."},
    {"vpn public hotspot cafe evil-twin", "On public Wi-Fi prefer HTTPS sites and a VPN. Fake hotspots (evil twins) copy real names, so confirm the network name with staff."},
    {"mitm man-in-the-middle eavesdrop eavesdropping sniffing interception", "A man-in-the-middle sits between you and a site and reads or changes traffic. HTTPS with a valid certificate is the main protection."},
    {"encryption encrypt decrypt cipher crypto cryptography", "Encryption scrambles data so only someone with the key can read it. Good encryption is public maths, only the key is secret."},
    {"hash hashing checksum sha md5 salt", "A hash is a one-way fingerprint of data: same input, same hash, and you cannot reverse it. Sites store salted hashes of passwords, not the passwords."},
    {"base64 encoding encode hex rot13 obfuscation encryption", "Encoding (base64, hex, rot13) is not encryption. Anyone can reverse it with no key, so never use it to hide a secret. CTFs love it."},
    {"https tls ssl padlock certificate", "HTTPS encrypts traffic to a site and a certificate proves the site's identity. The padlock means private, not safe: scam sites have it too."},
    {"dns domain nameserver resolver", "DNS turns names like example.com into addresses. Attackers abuse it with lookalike domains and poisoned answers."},
    {"ip address ipv4 ipv6 subnet gateway", "An IP address identifies a device on a network. The gateway is the router that leads to the internet. Your public address is the router's, not your device's."},
    {"mac address hardware", "A MAC address is a device's network hardware ID. It is only visible on the local network, and phones now randomise it to resist tracking."},
    {"port ports scan nmap listening", "A port is a numbered door on a device: 22 SSH, 80 web, 443 HTTPS. A port scan checks which doors answer. Only scan networks you own."},
    {"sql injection sqli database query", "SQL injection sneaks database commands into a form field. The fix is parameterised queries, never gluing user text into a query."},
    {"xss cross-site script scripting", "XSS makes a site run an attacker's script in your browser. Sites defend by escaping user text and using a content security policy."},
    {"zero-day zeroday 0day exploit vulnerability cve", "A zero-day is a flaw the vendor does not know about yet. A CVE is a public ID for a known flaw. Updating closes the known ones."},
    {"update updates patch patches", "Install updates promptly. Most real breaches use holes that already had a fix."},
    {"backup backups restore 3-2-1", "Follow 3-2-1: three copies, two kinds of storage, one offsite or offline. A backup you never test restoring is only a hope."},
    {"privilege least root sudo admin administrator", "Least privilege: give each account only what it needs. Root or admin can change anything, so use it only when required."},
    {"ssh key keys public private", "SSH logs in to a remote machine securely. A key pair has a public half you share and a private half you never share. Protect it with a passphrase."},
    {"brute-force bruteforce credential stuffing reuse breach", "Brute force tries many passwords. Credential stuffing tries leaked ones on other sites, which is why reusing a password is dangerous. Unique passwords stop it."},
    {"usb thumb drive found baiting rubber-ducky", "Never plug in a USB drive you found. It can pretend to be a keyboard and type attacks in seconds. Hand it to IT instead."},
    {"shoulder surfing screen privacy watching", "Shoulder surfing is someone watching you type a code or password. Cover the keypad, angle the screen, and use a privacy filter in public."},
    {"qr quishing code scan", "A QR code is just a link. Check where it leads before opening, especially on stickers, parking meters or unexpected mail."},
    {"default router iot camera firmware", "Change default passwords on routers and cameras and update their firmware. Factory defaults are published online."},
    {"incident breach compromised hacked response", "If you think you are hacked: disconnect the device, change passwords from a clean device, turn on 2-step login, tell the owner or IT, keep notes of what you saw."},
    {"log logs logging audit evidence forensics", "Logs record who did what and when. Investigators read them to build a timeline. Never edit them: evidence must stay untouched."},
    {"cookie cookies session token tracking", "A cookie keeps you logged in. If someone steals it they can act as you, so log out on shared devices and clear cookies there."},
    {"privacy permissions app apps data", "Give apps only the permissions they need and review them now and then. If a torch app wants your contacts, say no."},
    {"honeypot sandbox decoy trap", "A honeypot is a decoy system that attracts attackers so defenders can watch and learn. A sandbox runs suspicious files in a sealed box."},
    {"linux unix bash kernel", "Linux runs most servers and phones. The levels use its basic commands: ls, cd, cat, grep, chmod. Learning them is a real security skill."},
    {"osint recon reconnaissance footprint", "OSINT means open-source intelligence: learning about a target from public sources. Attackers do it first, so keep personal details off public profiles."},
};
static const int kTopics = (int)(sizeof TOPICS / sizeof TOPICS[0]);

int localTopicCount() { return kTopics; }
const char *localTopicAnswer(int i) { return (i >= 0 && i < kTopics) ? TOPICS[i].answer : ""; }
const char *localTopicKeys(int i) { return (i >= 0 && i < kTopics) ? TOPICS[i].keys : ""; }

static std::vector<std::string> words(const std::string &q) {
  std::string t = lower(sanitizeAscii(q));
  for (auto &c : t)
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) c = ' ';
  return splitWords(t);
}

static bool hasPhrase(const std::string &q, const char *phrase) {
  std::string t = " ";
  for (auto &w : words(q)) t += w + " ";
  return t.find(std::string(" ") + phrase + " ") != std::string::npos;
}

bool wantsGameHint(const std::string &q) {
  for (auto &x : words(q))
    if (x == "hint" || x == "hints" || x == "stuck" || x == "clue" || x == "clues") return true;
  std::string joined = " " + lower(q) + " ";
  return joined.find("what do i do") != std::string::npos || joined.find("help me") != std::string::npos || joined.find("i'm lost") != std::string::npos ||
         joined.find("im lost") != std::string::npos;
}

static const char *const kMenu =
    "I am Oyster's built-in helper: a fixed offline list, not an AI. Ask about:\n"
    "GAME: flags, hidden files, permissions, chmod, commands, score, levels, debrief, controls, Rizzler, lights, sound, notes, tools.\n"
    "CYBER: passwords, 2-step login, phishing, malware, ransomware, VPN, encryption, hashing, HTTPS, DNS, ports, SQL injection, backups, SSH, social engineering and more.\n"
    "Say hint for a hint on your level.";

LocalAnswer localHelp(const std::string &q) {
  LocalAnswer a;
  auto w = words(q);
  if (w.empty()) {
    a.text = kMenu;
    return a;
  }
  // small talk and "what can you do": answered honestly, never as AI
  if (hasPhrase(q, "topics") || hasPhrase(q, "menu") || hasPhrase(q, "help") || hasPhrase(q, "what can you do") || hasPhrase(q, "what do you know") ||
      hasPhrase(q, "what can i ask")) {
    a.matched = true;
    a.topic = -2;
    a.text = kMenu;
    return a;
  }
  if (hasPhrase(q, "hi") || hasPhrase(q, "hello") || hasPhrase(q, "hey") || hasPhrase(q, "yo") || hasPhrase(q, "sup")) {
    a.matched = true;
    a.topic = -2;
    a.text = "Hi! I'm Oyster's built-in helper on this deck. I work fully offline from a fixed list, so I'm not an AI. Ask a game or cyber question, or say topics.";
    return a;
  }
  if (hasPhrase(q, "who are you") || hasPhrase(q, "what are you") || hasPhrase(q, "your name")) {
    a.matched = true;
    a.topic = -2;
    a.text = "I'm Oyster, the helper built into this deck. Everything I say is a short fixed answer stored on the device: no cloud, no Wi-Fi, no AI guessing.";
    return a;
  }
  if (hasPhrase(q, "thanks") || hasPhrase(q, "thank you") || hasPhrase(q, "thx")) {
    a.matched = true;
    a.topic = -2;
    a.text = "Anytime. Go capture that flag!";
    return a;
  }

  int best = -1, bestScore = 0;
  for (int i = 0; i < kTopics; i++) {
    int score = 0;
    auto keys = splitWords(TOPICS[i].keys);
    for (auto &x : w) {  // each question word counts once per topic, for its best-matching keyword
      int wordBest = 0;
      for (size_t ki = 0; ki < keys.size(); ki++) {
        const std::string &k = keys[ki];
        bool hit = x == k || (x.size() >= 4 && k.size() >= 4 && (x.rfind(k, 0) == 0 || k.rfind(x, 0) == 0));
        if (hit) wordBest = std::max(wordBest, ki == 0 ? 2 : 1);
      }
      score += wordBest;
    }
    if (score > bestScore) { bestScore = score; best = i; }
  }
  if (best < 0) {
    a.text = "I don't have that in my fixed list. I know the game (flags, hidden files, permissions, chmod, score, controls) and cyber basics (passwords, phishing, malware, encryption, VPN, backups...). Say topics for the full list.";
    return a;
  }
  a.matched = true;
  a.topic = best;
  a.text = TOPICS[best].answer;
  return a;
}

}  // namespace dk
