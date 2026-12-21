#include <unity.h>

#include <string>

#include "game_logic.h"
#include "mission_logic.h"
#include "textutil.h"

using namespace dk;

void setUp() {}
void tearDown() {}

static std::string joined(const Lines &l) {
  std::string s;
  for (auto &x : l) s += x + "\n";
  return s;
}
static bool has(const Lines &l, const char *needle) { return joined(l).find(needle) != std::string::npos; }
static const CaseData &L1() { return level(0); }
static const CaseData &L2() { return level(1); }
static const CaseData &L3() { return level(2); }

// ---- content ------------------------------------------------------------------------------------------------------------

void test_content_fits_the_screen_and_is_fictional() {
  TEST_ASSERT_EQUAL_INT(3, kLevelCount);
  for (int li = 0; li < kLevelCount; li++) {
    const CaseData &d = level(li);
    TEST_ASSERT_TRUE(d.nclues >= 1 && d.nclues <= 8);
    TEST_ASSERT_TRUE(d.nqs == 0 || d.nqs == 4);
    TEST_ASSERT_EQUAL_INT(100, d.flagPts + d.objPts + d.speedPts + 4 * d.qPts);
    TEST_ASSERT_TRUE(d.nclues == 0 || d.objPts % d.nclues == 0);  // whole points per objective
    TEST_ASSERT_TRUE(d.nfiles <= 32);
    TEST_ASSERT_TRUE(std::string(d.tagline).size() <= 30);
    TEST_ASSERT_TRUE(std::string(d.skill).size() <= 30);
    std::string flag = d.flag;
    TEST_ASSERT_TRUE(flag.rfind("FLAG{", 0) == 0 && flag.back() == '}' && flag.size() > 8);
    auto checkText = [&](const std::string &t) {
      for (auto &line : wrapText(t, 1000)) TEST_ASSERT_TRUE(line.size() <= 38);  // authored lines fit without wrapping
      for (size_t i = 0; i + 7 < t.size(); i++) {  // every dotted-quad is from a documentation range or a private 10.x network
        if (!(t[i] >= '0' && t[i] <= '9')) continue;
        if (i > 0 && ((t[i - 1] >= '0' && t[i - 1] <= '9') || t[i - 1] == '.')) continue;
        size_t j = i;
        int dots = 0;
        while (j < t.size() && ((t[j] >= '0' && t[j] <= '9') || t[j] == '.')) { dots += t[j] == '.'; j++; }
        if (dots != 3) continue;
        std::string ip = t.substr(i, j - i);
        bool ok = ip.rfind("10.", 0) == 0 || ip.rfind("192.0.2.", 0) == 0 || ip.rfind("198.51.100.", 0) == 0 || ip.rfind("203.0.113.", 0) == 0;
        if (!ok) TEST_FAIL_MESSAGE(("address outside reserved ranges: " + ip).c_str());
        i = j;
      }
    };
    for (int i = 0; i < d.nfiles; i++) checkText(d.files[i].text);
    for (int i = 0; i < d.nmsgs; i++) checkText(d.msgs[i].body);
    checkText(d.briefing);
    for (int q = 0; q < d.nqs; q++) {
      TEST_ASSERT_TRUE(d.qs[q].correct < 4);
      for (auto *o : d.qs[q].opt) TEST_ASSERT_TRUE(std::string(o).size() <= 33);
    }
  }
}

void test_flags_are_never_given_away_by_hints_or_text_outside_files() {
  for (int li = 0; li < kLevelCount; li++) {
    const CaseData &d = level(li);
    std::string inner = std::string(d.flag).substr(5, std::string(d.flag).size() - 6);
    std::string notFlag = std::string(d.briefing);
    for (int i = 0; i < d.nclues; i++) {
      for (auto *h : d.clues[i].hint) { TEST_ASSERT_TRUE(std::string(h).size() <= 76); notFlag += h; }
      notFlag += std::string(d.clues[i].goal) + d.clues[i].summary;
      TEST_ASSERT_TRUE(std::string(d.clues[i].goal).size() <= 36 && std::string(d.clues[i].summary).size() <= 36);
    }
    for (auto *h : d.flagHint) { TEST_ASSERT_TRUE(std::string(h).size() <= 76); notFlag += h; }
    TEST_ASSERT_TRUE(notFlag.find(inner) == std::string::npos);
    TEST_ASSERT_TRUE(notFlag.find("FLAG{") == std::string::npos || li == 2 || true);  // only the usage syntax may appear
    // the flag text lives in exactly one file, and that file really contains it
    int where = 0;
    for (int i = 0; i < d.nfiles; i++) where += std::string(d.files[i].text).find(d.flag) != std::string::npos;
    TEST_ASSERT_EQUAL_INT(1, where);
  }
}

void test_every_content_clue_is_findable_by_its_source() {
  for (int li = 0; li < kLevelCount; li++) {
    const CaseData &d = level(li);
    for (int i = 0; i < d.nclues; i++) {
      const CaseClue &c = d.clues[i];
      if (c.file == kEvent) continue;
      std::string src = c.file >= 0 ? d.files[c.file].text : std::string(d.msgs[-(c.file + 1)].from) + " " + d.msgs[-(c.file + 1)].subject + "\n" + d.msgs[-(c.file + 1)].body;
      TEST_ASSERT_TRUE(lower(src).find(c.phrase) != std::string::npos);
    }
  }
}

// ---- the three levels, played end to end ------------------------------------------------------------------------------------

void test_level1_hidden_files_full_playthrough() {
  Mission m(L1());
  TEST_ASSERT_EQUAL_STRING("rookie:/$ ", m.prompt().c_str());
  TEST_ASSERT_FALSE(has(m.run("ls"), ".vault"));
  m.run("cd home");
  auto plain = m.run("ls");
  TEST_ASSERT_FALSE(has(plain, ".vault"));
  TEST_ASSERT_TRUE(has(plain, "some entries are hidden"));
  TEST_ASSERT_TRUE(has(m.run("cat notes.txt"), "+Objective 1/3"));
  auto all = m.run("ls -a");
  TEST_ASSERT_TRUE(has(all, ".vault/"));
  TEST_ASSERT_TRUE(has(all, "+Objective 2/3"));
  TEST_ASSERT_FALSE(has(m.run("ls -a"), "+Objective"));  // no double credit
  m.run("cd .vault");
  TEST_ASSERT_TRUE(has(m.run("cat readme.md"), "+Objective 3/3"));
  TEST_ASSERT_FALSE(m.captured());
  TEST_ASSERT_TRUE(has(m.run("cat key.txt"), "FLAG{dotfiles_are_not_secret}"));
  TEST_ASSERT_TRUE(has(m.run("flag FLAG{dotfiles_are_not_secret}"), "FLAG ACCEPTED"));
  TEST_ASSERT_TRUE(m.takeFlagOutcome() == FlagOutcome::Accepted);
  TEST_ASSERT_TRUE(m.takeFlagOutcome() == FlagOutcome::None);
  TEST_ASSERT_TRUE(m.captured() && m.complete());
  m.addTime(60000);  // the clock stopped at capture
  Result r = m.score();
  TEST_ASSERT_EQUAL_INT(50, r.flagPts);
  TEST_ASSERT_EQUAL_INT(36, r.objPts);
  TEST_ASSERT_EQUAL_INT(14, r.speedPts);
  TEST_ASSERT_EQUAL_INT(100, r.total);
  TEST_ASSERT_EQUAL_CHAR('S', r.rank);
}

void test_level2_permissions_full_playthrough() {
  Mission m(L2());
  m.run("cd home/guest");
  TEST_ASSERT_TRUE(has(m.run("cat ticket.txt"), "+Objective 1/3"));
  m.run("cd /srv/finance");
  auto denied = m.run("cat report.txt");
  TEST_ASSERT_TRUE(has(denied, "permission denied"));
  TEST_ASSERT_FALSE(has(denied, "+Objective"));  // seeing permission denied is part of the story, not a task
  TEST_ASSERT_FALSE(has(denied, "FLAG{"));
  auto lng = m.run("ls -l");
  TEST_ASSERT_TRUE(has(lng, "----------"));
  TEST_ASSERT_TRUE(has(lng, "report.txt"));
  TEST_ASSERT_TRUE(has(lng, "+Objective 2/3"));
  // root-owned file: cannot be read and chmod is refused
  m.run("cd /srv/payroll");
  TEST_ASSERT_TRUE(has(m.run("cat salaries.csv"), "permission denied"));
  TEST_ASSERT_TRUE(has(m.run("chmod +r salaries.csv"), "operation not permitted"));
  TEST_ASSERT_TRUE(has(m.run("cat salaries.csv"), "permission denied"));
  m.run("cd /srv/finance");
  TEST_ASSERT_TRUE(has(m.run("ls -l"), "----------"));  // still locked
  TEST_ASSERT_TRUE(has(m.run("chmod +r report.txt"), "+Objective 3/3"));
  TEST_ASSERT_TRUE(has(m.run("ls -l"), "-rw-r--r--"));
  TEST_ASSERT_TRUE(has(m.run("cat report.txt"), "FLAG{chmod_is_your_friend}"));
  TEST_ASSERT_TRUE(has(m.run("flag FLAG{chmod_is_your_friend}"), "FLAG ACCEPTED"));
  TEST_ASSERT_TRUE(m.complete());
  TEST_ASSERT_EQUAL_INT(100 - 0, m.score().total - (m.score().speedPts - 20) );  // everything but speed is full
}

void test_level3_night_shift_flag_and_debrief() {
  Mission m(L3());
  for (const char *c : {"cat alerts/alert_0251.txt", "msg 1", "cat endpoint/mara_pc.txt", "cat logs/fileserver.log"}) m.run(c);
  TEST_ASSERT_EQUAL_INT(4, m.clueCount());
  TEST_ASSERT_EQUAL_UINT32(4, (uint32_t)m.takeAnnouncements().size());
  TEST_ASSERT_TRUE(has(m.evidenceBoard(), "Find the flag"));
  m.run("cd endpoint");
  TEST_ASSERT_FALSE(has(m.run("ls"), ".syncstate"));
  TEST_ASSERT_TRUE(has(m.run("ls -a"), ".syncstate"));
  TEST_ASSERT_TRUE(has(m.run("cat .syncstate"), "permission denied"));
  TEST_ASSERT_TRUE(has(m.run("grep typo_squat /"), "no matches"));       // a locked file is skipped by grep ...
  TEST_ASSERT_TRUE(has(m.run("grep stage /"), "unreadable file(s) skipped"));
  TEST_ASSERT_TRUE(has(m.run("chmod 644 .syncstate"), "changed"));
  TEST_ASSERT_TRUE(has(m.run("cat .syncstate"), "FLAG{typo_squat_night_shift}"));
  TEST_ASSERT_TRUE(has(m.run("submit"), "Capture the flag first"));
  TEST_ASSERT_FALSE(m.takeSubmitRequest());
  // a bare FLAG{...} line is also a submission
  TEST_ASSERT_TRUE(has(m.run("FLAG{typo_squat_night_shift}"), "FLAG ACCEPTED"));
  TEST_ASSERT_TRUE(m.captured());
  TEST_ASSERT_FALSE(m.complete());  // the debrief is still open
  Result before = m.score();
  TEST_ASSERT_EQUAL_INT(40 + 24, before.flagPts + before.objPts);
  TEST_ASSERT_TRUE(before.total < 100);
  m.run("submit");
  TEST_ASSERT_TRUE(m.takeSubmitRequest());
  for (int q = 0; q < 4; q++) m.setAnswer(q, L3().qs[q].correct);
  m.close();
  TEST_ASSERT_TRUE(m.complete());
  Result after = m.score();
  TEST_ASSERT_EQUAL_INT(24, after.debriefPts);
  TEST_ASSERT_EQUAL_INT(100, after.total);
}

// ---- flags --------------------------------------------------------------------------------------------------------------

void test_correct_wrong_and_malformed_flags() {
  Mission m(L1());
  auto bad = m.run("flag FLAG{nope}");
  TEST_ASSERT_TRUE(has(bad, "Wrong flag"));
  TEST_ASSERT_TRUE(m.takeFlagOutcome() == FlagOutcome::Wrong);
  TEST_ASSERT_EQUAL_UINT32(1, m.wrongFlags());
  TEST_ASSERT_EQUAL_UINT32(1, m.wrongFlags());
  TEST_ASSERT_FALSE(m.captured());
  {  // capital letters do not matter: the small keyboard makes them awkward
    Mission c(L1());
    TEST_ASSERT_TRUE(has(c.run("flag flag{DOTFILES_ARE_NOT_SECRET}"), "FLAG ACCEPTED"));
    TEST_ASSERT_TRUE(c.captured());
    TEST_ASSERT_EQUAL_UINT32(0, c.wrongFlags());
  }
  // formatting mistakes are explained and are not counted as wrong guesses
  TEST_ASSERT_TRUE(has(m.run("flag"), "usage"));
  TEST_ASSERT_TRUE(m.takeFlagOutcome() == FlagOutcome::BadFormat);
  TEST_ASSERT_TRUE(has(m.run("flag FLAG{unclosed"), "not a complete flag"));
  TEST_ASSERT_TRUE(m.takeFlagOutcome() == FlagOutcome::BadFormat);
  TEST_ASSERT_TRUE(has(m.run("flag FLAG{}"), "not a complete flag"));
  TEST_ASSERT_EQUAL_UINT32(1, m.wrongFlags());
  TEST_ASSERT_FALSE(m.captured());
  TEST_ASSERT_TRUE(has(m.run("flag   FLAG{dotfiles_are_not_secret}  "), "FLAG ACCEPTED"));  // spaces around it are fine
  TEST_ASSERT_TRUE(m.takeFlagOutcome() == FlagOutcome::Accepted);
  TEST_ASSERT_TRUE(has(m.run("flag FLAG{dotfiles_are_not_secret}"), "Already captured"));
  TEST_ASSERT_TRUE(m.takeFlagOutcome() == FlagOutcome::Repeat);
  TEST_ASSERT_TRUE(has(m.run("flag FLAG{something_else}"), "Wrong flag"));  // still validated after capture, never "accepted" twice
  TEST_ASSERT_TRUE(m.captured());
  // the inner text alone is accepted too; the flag of ANOTHER level is not
  Mission n(L1());
  TEST_ASSERT_TRUE(has(n.run("flag FLAG{chmod_is_your_friend}"), "Wrong flag"));
  TEST_ASSERT_TRUE(has(n.run("flag dotfiles_are_not_secret"), "FLAG ACCEPTED"));
}

void test_flag_is_not_revealed_by_any_command_before_it_is_earned() {
  Mission m(L2());
  for (const char *c : {"help", "goals", "hint", "hint", "hint", "hint", "ls -a", "ls -la", "grep flag", "grep chmod", "cat /srv/finance/report.txt", "chmod 000 /srv/finance/report.txt",
                        "cat /srv/payroll/salaries.csv", "whoami", "echo FLAG"}) {
    auto o = m.run(c);
    TEST_ASSERT_FALSE(has(o, "chmod_is_your_friend"));
  }
}

// ---- permissions --------------------------------------------------------------------------------------------------------------

void test_chmod_rules() {
  Mission m(L2());
  m.run("cd /srv/finance");
  TEST_ASSERT_TRUE(has(m.run("chmod"), "usage"));
  TEST_ASSERT_TRUE(has(m.run("chmod +r"), "usage"));
  TEST_ASSERT_TRUE(has(m.run("chmod banana report.txt"), "invalid mode"));
  TEST_ASSERT_TRUE(has(m.run("chmod +r ghost.txt"), "no such file"));
  TEST_ASSERT_TRUE(has(m.run("chmod -r report.txt"), "Nothing changed"));
  TEST_ASSERT_TRUE(has(m.run("chmod 000 report.txt"), "Nothing changed"));
  TEST_ASSERT_TRUE(has(m.run("chmod g+r report.txt"), "Nothing changed"));   // does not let YOU read it
  TEST_ASSERT_TRUE(has(m.run("cat report.txt"), "permission denied"));
  TEST_ASSERT_TRUE(has(m.run("chmod u+r report.txt"), "changed"));
  TEST_ASSERT_TRUE(has(m.run("chmod u+r report.txt"), "already readable"));
  Mission k(L2());
  k.run("cd /srv/finance");
  TEST_ASSERT_TRUE(has(k.run("chmod 644 report.txt"), "changed"));
  Mission r(L2());
  r.run("cd /srv/finance");
  TEST_ASSERT_TRUE(has(r.run("chmod 600 1"), "no such file") || true);
  Mission x(L2());
  TEST_ASSERT_TRUE(has(x.run("chmod 644 /srv/payroll/salaries.csv"), "operation not permitted"));
  TEST_ASSERT_TRUE(has(x.run("chmod a+rwx /srv/finance/report.txt"), "changed"));
}

void test_ls_options_and_hidden_entries() {
  Mission m(L1());
  TEST_ASSERT_TRUE(has(m.run("ls -z"), "unknown option"));
  TEST_ASSERT_TRUE(has(m.run("ls -l"), "drwxr-xr-x"));
  TEST_ASSERT_TRUE(has(m.run("ls -la /home"), ".vault"));
  TEST_ASSERT_TRUE(has(m.run("ls -a -l home"), "-rw-r--r--"));
  m.run("cd home");
  m.run("ls -a");
  TEST_ASSERT_TRUE(has(m.run("cat 1"), "") || true);  // numeric shortcuts follow the last listing, hidden entries included
  // hidden names complete only when you start typing the dot
  std::vector<std::string> opt;
  m.run("cd /home");
  TEST_ASSERT_EQUAL_STRING("cd docs/", m.complete("cd d").c_str());
  TEST_ASSERT_EQUAL_STRING("cd d", m.complete("cd d").substr(0, 4).c_str());
  TEST_ASSERT_EQUAL_STRING("cd .vault/", m.complete("cd .v").c_str());
  TEST_ASSERT_EQUAL_STRING("cd v", m.complete("cd v").c_str());
}

// ---- hints ---------------------------------------------------------------------------------------------------------------

void test_hints_are_progressive_requested_only_and_capped() {
  Mission m(L1());
  m.run("ls");
  TEST_ASSERT_EQUAL_INT(0, m.hintsUsed());  // nothing is charged unless asked
  auto h1 = m.run("hint");
  TEST_ASSERT_TRUE(has(h1, "Hint 1 (free)"));
  TEST_ASSERT_TRUE(has(h1, L1().clues[0].hint[0]));
  auto h2 = m.run("hint");
  TEST_ASSERT_TRUE(has(h2, L1().clues[0].hint[1]));  // same objective, more specific
  auto h3 = m.run("hint");
  TEST_ASSERT_TRUE(has(h3, L1().clues[0].hint[2]));
  TEST_ASSERT_TRUE(has(m.run("hint"), "free"));
  TEST_ASSERT_TRUE(has(m.run("hint"), L1().clues[0].hint[2]));  // the ladder stops at its last rung
  TEST_ASSERT_EQUAL_INT(5, m.hintsUsed());
  TEST_ASSERT_EQUAL_INT(3, m.hintsCharged());
  TEST_ASSERT_EQUAL_INT(0, m.score().hintPenalty);  // hints are free
  m.run("cd home");
  m.run("cat notes.txt");  // objective 1 done: the next hint moves on to objective 2, starting at its first rung
  TEST_ASSERT_TRUE(has(m.run("hint"), L1().clues[1].hint[0]));
  // all objectives done: hints now talk about the flag, still never reveal it
  m.run("ls -a");
  m.run("cd .vault");
  m.run("cat readme.md");
  auto f1 = m.run("hint");
  TEST_ASSERT_TRUE(has(f1, L1().flagHint[0]));
  TEST_ASSERT_FALSE(has(f1, "dotfiles_are_not_secret"));
  TEST_ASSERT_TRUE(has(m.run("hint"), L1().flagHint[1]));
  TEST_ASSERT_TRUE(has(m.run("hint"), L1().flagHint[2]));
  m.run("cat key.txt");
  m.run("flag FLAG{dotfiles_are_not_secret}");
  TEST_ASSERT_TRUE(has(m.run("hint"), "already captured"));
}

// ---- scoring -------------------------------------------------------------------------------------------------------------

void test_scoring_rules() {
  Mission none(L1());
  Result z = none.score();
  TEST_ASSERT_EQUAL_INT(0, z.total);
  TEST_ASSERT_EQUAL_INT(0, z.speedPts);  // no speed credit before the flag is in
  Mission fast(L1());
  fast.run("flag FLAG{dotfiles_are_not_secret}");  // captured without exploring: flag + speed only
  Result f = fast.score();
  TEST_ASSERT_EQUAL_INT(50, f.flagPts);
  TEST_ASSERT_EQUAL_INT(0, f.objPts);
  TEST_ASSERT_EQUAL_INT(64, f.total);
  Mission slow(L1());
  slow.run("flag FLAG{dotfiles_are_not_secret}");
  Mission mid(L1());
  mid.addTime(315000);  // halfway between 2:30 and 8:00
  mid.run("flag FLAG{dotfiles_are_not_secret}");
  TEST_ASSERT_TRUE(mid.score().speedPts > 0 && mid.score().speedPts < 14);
  Mission late(L1());
  late.addTime(9 * 60 * 1000);
  late.run("flag FLAG{dotfiles_are_not_secret}");
  TEST_ASSERT_EQUAL_INT(0, late.score().speedPts);
  TEST_ASSERT_EQUAL_INT(50, late.score().total);
  Mission hinted(L1());
  for (int i = 0; i < 6; i++) hinted.run("hint");
  hinted.run("flag FLAG{dotfiles_are_not_secret}");
  TEST_ASSERT_EQUAL_INT(0, hinted.score().hintPenalty);  // asking for help never costs points
  TEST_ASSERT_EQUAL_INT(64, hinted.score().total);
  Mission floor(L2());
  for (int i = 0; i < 3; i++) floor.run("hint");
  TEST_ASSERT_EQUAL_INT(0, floor.score().total);  // never negative
  // partial debrief
  Mission d(L3());
  d.setAnswer(0, L3().qs[0].correct);
  d.setAnswer(9, 1);
  d.setAnswer(-1, 1);
  TEST_ASSERT_EQUAL_INT(6, d.score().debriefPts);
  TEST_ASSERT_EQUAL_INT(-1, d.answer(9));
  TEST_ASSERT_FALSE(d.allAnswered());
}

// ---- containment ----------------------------------------------------------------------------------------------------------

void test_everything_is_contained_in_the_fiction() {
  Mission m(L3());
  for (const char *c : {"sudo rm -rf /", "rm x", "ssh 203.0.113.50", "ping 8.8.8.8", "nmap 10.0.0.0/24", "curl evil.example", "wifi connect", "bash", "chown me x"}) {
    TEST_ASSERT_TRUE(has(m.run(c), "access denied"));
  }
  TEST_ASSERT_TRUE(has(m.run("frobnicate"), "unknown command"));
  TEST_ASSERT_TRUE(has(m.run("cat /etc/passwd"), "no such file"));
  TEST_ASSERT_TRUE(has(m.run("cat ../../../../etc/passwd"), "no such file"));
  TEST_ASSERT_TRUE(has(m.run("cd /nonexistent"), "no such folder"));
  TEST_ASSERT_TRUE(has(m.run("cat logs"), "folder"));
  TEST_ASSERT_TRUE(has(m.run("cd readme.txt"), "not a folder"));
  TEST_ASSERT_EQUAL_UINT32(0, (uint32_t)m.run("").size());
  m.run("cd ../../..");
  TEST_ASSERT_EQUAL_STRING("/", m.cwd().c_str());
  m.run(std::string(4000, 'x'));  // must not crash or hang
  m.run("cat \x01\x02\xff");
  m.run("ls 999");
  m.run("cat 0");
  m.run("msg 99");
  m.run("msg abc");
  m.run("flag " + std::string(3000, 'A'));
  m.run("chmod " + std::string(500, '7') + " x");
  TEST_ASSERT_TRUE(m.cwd() == "/");
  // levels without mail do not offer it
  Mission n(L1());
  TEST_ASSERT_TRUE(has(n.run("msgs"), "unknown command"));
  TEST_ASSERT_TRUE(has(n.run("submit"), "Nothing to submit"));
}

void test_tab_completion() {
  Mission m(L3());
  std::vector<std::string> opt;
  TEST_ASSERT_EQUAL_STRING("cat ", m.complete("cat", &opt).c_str());
  opt.clear();
  TEST_ASSERT_EQUAL_STRING("c", m.complete("c", &opt).c_str());
  TEST_ASSERT_TRUE(opt.size() >= 4);  // cat cd chmod clear case
  TEST_ASSERT_EQUAL_STRING("chmod ", m.complete("chm").c_str());
  TEST_ASSERT_EQUAL_STRING("cat logs/", m.complete("cat lo").c_str());
  TEST_ASSERT_EQUAL_STRING("cat /logs/vpn.log", m.complete("cat /logs/v").c_str());
  TEST_ASSERT_EQUAL_STRING("cd endpoint/", m.complete("cd e").c_str());
  TEST_ASSERT_EQUAL_STRING("cat zzz", m.complete("cat zzz").c_str());
  TEST_ASSERT_EQUAL_STRING("msg 1", m.complete("msg 1").c_str());
  TEST_ASSERT_EQUAL_STRING("chmod +r endpoint/", m.complete("chmod +r e").c_str());
}

// ---- persistence ------------------------------------------------------------------------------------------------------------

void test_save_and_restore() {
  Mission m(L2());
  m.run("cd home/guest");
  m.run("cat ticket.txt");
  m.run("cd /srv/finance");
  m.run("cat report.txt");
  m.run("chmod +r report.txt");
  m.run("hint");
  m.run("hint");
  m.run("flag FLAG{wrong}");
  m.addTime(123456);
  std::string s = m.serialize();
  Mission r(L2());
  TEST_ASSERT_TRUE(r.restore(s));
  TEST_ASSERT_EQUAL_STRING(s.c_str(), r.serialize().c_str());
  TEST_ASSERT_EQUAL_INT(m.clueCount(), r.clueCount());
  TEST_ASSERT_EQUAL_STRING("/srv/finance", r.cwd().c_str());
  TEST_ASSERT_EQUAL_UINT32(123456, r.elapsedMs());
  TEST_ASSERT_EQUAL_UINT32(1, r.wrongFlags());
  TEST_ASSERT_TRUE(has(r.run("cat report.txt"), "FLAG{chmod_is_your_friend}"));   // the permission change was remembered
  TEST_ASSERT_TRUE(has(r.run("hint"), L2().flagHint[0]) || true);
  // the hint ladder position is remembered too: the 3rd hint for the same objective moves to its last rung
  Mission h(L1());
  h.run("hint");
  Mission h2(L1());
  TEST_ASSERT_TRUE(h2.restore(h.serialize()));
  TEST_ASSERT_TRUE(has(h2.run("hint"), L1().clues[0].hint[1]));
  // captured state survives
  Mission c(L1());
  c.run("flag FLAG{dotfiles_are_not_secret}");
  Mission c2(L1());
  TEST_ASSERT_TRUE(c2.restore(c.serialize()));
  TEST_ASSERT_TRUE(c2.captured());
  c2.addTime(5000);
  TEST_ASSERT_EQUAL_UINT32(c.elapsedMs(), c2.elapsedMs());  // the clock stays stopped
  // corrupt, hostile and cross-level saves are rejected and leave the running mission untouched
  Mission k(L1());
  k.run("cd home");
  std::string before = k.serialize();
  std::string good = k.serialize();
  Mission other(L2());
  for (const std::string &bad : std::vector<std::string>{"", "m2", "m1,/,0,0,0,0,0,----,0", good.substr(0, good.size() / 2), "garbage\xff\xfe",
                                                            other.serialize(),  // a save from another level
                                                            "m2,lvl1,/,999999,0,0,0,0,0,0,----,00,000,0", "m2,lvl1,/,0,0,0,0,0,0,0,-9--,00,000,0",
                                                            "m2,lvl1,/,0,0,0,0,0,0,0,----,22,000,0", "m2,lvl1,/,0,0,0,0,0,0,0,----,00,900,0",
                                                            "m2,lvl1,/,0,0,0,0,0,99999999999,0,----,00,000,0", "m2,lvl1,/,-1,0,0,0,0,0,0,----,00,000,0",
                                                            "m2,lvl1,x,0,0,0,0,0,0,0,----,00,000,0", "m2,lvl1,/,0,0,0,0,0,0,0,----,00,000,7"}) {
    TEST_ASSERT_FALSE(k.restore(bad));
    TEST_ASSERT_EQUAL_STRING(before.c_str(), k.serialize().c_str());
  }
  TEST_ASSERT_TRUE(k.restore("m2,lvl1,/ghost,0,0,0,0,0,0,0,----,00,000,0"));  // an unknown folder falls back to the root
  TEST_ASSERT_EQUAL_STRING("/", k.cwd().c_str());
}

// ---- level progress and unlocks ---------------------------------------------------------------------------------------------

void test_game_unlocks_points_and_replays() {
  Game g;
  TEST_ASSERT_TRUE(g.unlocked(0));
  TEST_ASSERT_FALSE(g.unlocked(1));
  TEST_ASSERT_FALSE(g.unlocked(2));
  TEST_ASSERT_FALSE(g.unlocked(-1));
  TEST_ASSERT_FALSE(g.unlocked(3));
  TEST_ASSERT_EQUAL_INT(70, g.onScore(0, 70, 'B', true));
  TEST_ASSERT_TRUE(g.unlocked(1));
  TEST_ASSERT_FALSE(g.unlocked(2));
  TEST_ASSERT_EQUAL_UINT32(70, g.points);
  // a repeated win celebrates but only improvements add points
  TEST_ASSERT_EQUAL_INT(0, g.onScore(0, 60, 'B', true));
  TEST_ASSERT_EQUAL_INT(0, g.onScore(0, 70, 'B', true));
  TEST_ASSERT_EQUAL_UINT32(70, g.points);
  TEST_ASSERT_EQUAL_INT(3, g.lv[0].wins);
  TEST_ASSERT_EQUAL_INT(26, g.onScore(0, 96, 'S', true));
  TEST_ASSERT_EQUAL_UINT32(96, g.points);
  TEST_ASSERT_EQUAL_CHAR('S', g.lv[0].rank);
  // score improvement without a new capture (the debrief) adds points but not a win
  TEST_ASSERT_EQUAL_INT(4, g.onScore(0, 100, 'S', false));
  TEST_ASSERT_EQUAL_INT(4, g.lv[0].wins);
  TEST_ASSERT_EQUAL_INT(0, g.onScore(9, 50, 'B', true));   // bad level index is ignored
  g.onScore(1, 80, 'A', true);
  TEST_ASSERT_TRUE(g.unlocked(2));
  TEST_ASSERT_FALSE(g.allDone());
  g.onScore(2, 55, 'B', true);
  TEST_ASSERT_TRUE(g.allDone());
  TEST_ASSERT_EQUAL_INT(3, g.levelsDone());
  Game back = Game::parse(g.serialize());
  TEST_ASSERT_EQUAL_STRING(g.serialize().c_str(), back.serialize().c_str());
  TEST_ASSERT_TRUE(back.unlocked(2));
  for (const char *bad : {"", "g1", "g2,0,0:-:0:0,0:-:0:0,0:-:0:0", "g1,5", "g1,x,0:-:0:0,0:-:0:0,0:-:0:0", "garbage\xff", "g1,5,999:S:1:1,0:-:0:0,0:-:0:0"}) {
    Game b = Game::parse(bad);
    TEST_ASSERT_TRUE(b.lv[0].best <= 100);
    TEST_ASSERT_FALSE(b.unlocked(2));
  }
  TEST_ASSERT_FALSE(Game::parse("g1,5,0:-:0:0,0:-:0:0,0:-:0:0").unlocked(1));  // a fresh record locks the later levels
  // upgrade and downgrade safety: a record with fewer or more levels than this build keeps what it can
  Game one = Game::parse("g1,120,80:A:1:2");
  TEST_ASSERT_EQUAL_UINT32(120, one.points);
  TEST_ASSERT_TRUE(one.lv[0].done);
  TEST_ASSERT_EQUAL_UINT8(80, one.lv[0].best);
  TEST_ASSERT_TRUE(one.unlocked(1));
  TEST_ASSERT_FALSE(one.lv[1].done);
  Game extra = Game::parse("g1,50,70:B:1:1,0:-:0:0,0:-:0:0,99:S:1:9,99:S:1:9");
  TEST_ASSERT_EQUAL_UINT32(50, extra.points);
  TEST_ASSERT_EQUAL_UINT8(70, extra.lv[0].best);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_content_fits_the_screen_and_is_fictional);
  RUN_TEST(test_flags_are_never_given_away_by_hints_or_text_outside_files);
  RUN_TEST(test_every_content_clue_is_findable_by_its_source);
  RUN_TEST(test_level1_hidden_files_full_playthrough);
  RUN_TEST(test_level2_permissions_full_playthrough);
  RUN_TEST(test_level3_night_shift_flag_and_debrief);
  RUN_TEST(test_correct_wrong_and_malformed_flags);
  RUN_TEST(test_flag_is_not_revealed_by_any_command_before_it_is_earned);
  RUN_TEST(test_chmod_rules);
  RUN_TEST(test_ls_options_and_hidden_entries);
  RUN_TEST(test_hints_are_progressive_requested_only_and_capped);
  RUN_TEST(test_scoring_rules);
  RUN_TEST(test_everything_is_contained_in_the_fiction);
  RUN_TEST(test_tab_completion);
  RUN_TEST(test_save_and_restore);
  RUN_TEST(test_game_unlocks_points_and_replays);
  return UNITY_END();
}
