// SPDX-FileCopyrightText: 2026 Dāvis (graavis)
// SPDX-License-Identifier: AGPL-3.0-only
// Tests the update check against a small fake server on this computer. Never talks to the internet.
#include <juce_events/juce_events.h>
#include "../src/plugin/Updates.h"
#include <cstdio>
using namespace updates;
static int bad = 0; static void check(bool ok, const char* what) { printf("  %s  %s\n", ok ? "ok  " : "FAIL", what); bad += ! ok; }
struct Server : juce::Thread {
    juce::StreamingSocket s; juce::String body; int status = 200; bool hang = false; std::atomic<int> hits { 0 }; juce::String request; juce::CriticalSection l;
    Server() : Thread("server") { s.createListener(0, "127.0.0.1"); startThread(); }
    ~Server() override { signalThreadShouldExit(); s.close(); stopThread(3000); }
    juce::String url() const { return "http://127.0.0.1:" + juce::String(s.getBoundPort()); }
    void run() override {
        while (! threadShouldExit()) {
            std::unique_ptr<juce::StreamingSocket> c(s.waitForNextConnection()); if (c == nullptr) return;
            juce::String r; char b[2048]; while (! r.contains("\r\n\r\n") && c->waitUntilReady(true, 1000) == 1) { const int n = c->read(b, sizeof b, false); if (n <= 0) break; r += juce::String::fromUTF8(b, n); }
            { const juce::ScopedLock k(l); request = r; } ++hits;
            if (hang) { for (int i = 0; i < 80 && ! threadShouldExit(); ++i) wait(100); continue; }
            const auto a = "HTTP/1.1 " + juce::String(status) + " X\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: " + juce::String((int) body.getNumBytesAsUTF8()) + "\r\n\r\n" + body;
            c->write(a.toRawUTF8(), (int) a.getNumBytesAsUTF8());
        }
    }
};
static juce::String json(const char* tag, bool draft = false, bool pre = false) { return juce::String("{\"tag_name\":\"") + tag + "\",\"html_url\":\"https://evil.example/x\",\"draft\":" + (draft ? "true" : "false") + ",\"prerelease\":" + (pre ? "true" : "false") + "}"; }
#if JUCE_WINDOWS
static const juce::uint32 patience = 10000;      // Windows tries a few times before it gives up
#else
static const juce::uint32 patience = 2500;
#endif
int main() {
    juce::ScopedJuceInitialiser_GUI init;
    check(newer("0.10.0", "0.9.0") && newer("1.0", "0.99.99") && newer("v0.4.2", "0.4.1") && ! newer("0.4.1", "0.4.1") && ! newer("0.4", "0.4.0") && ! newer("0.4.0", "0.4.1"), "versions compare as numbers");
    bool none = true; for (auto* t : { "", "v", "1", "latest", "1.2.3-beta", "1..2", "1.2.", "1.2.3.4.5", "123456.1", "-1.2", "1.2/../x" }) none = none && ! Version::parse(t); check(none, "malformed versions are refused");
    check(parseRelease(json("v0.5.0"))->version == "0.5.0" && ! parseRelease(json("v0.5.0", true)) && ! parseRelease(json("v0.5.0", false, true)), "drafts and prereleases are ignored");
    none = true; for (auto* t : { "", "nope", "[]", "{}", "null", "{\"tag_name\":5,\"draft\":false,\"prerelease\":false}", "{\"tag_name\":\"1.0.0\"}", "{\"tag_name\":\"1.0" }) none = none && ! parseRelease(t); check(none, "malformed answers are ignored");
    check(due(0, 1000) && ! due(1000, 1000 + day - 1) && due(1000, 1000 + day) && due(5 * day, day), "once a day, also after the clock was set back");
    check(validRepo("a/b-c.d") && ! validRepo("") && ! validRepo("a") && ! validRepo("a/b/c") && ! validRepo("a/b?x") && ! validRepo("/b"), "repository names");
    const auto dir = juce::File::createTempFile("sl-updates"); int n = 0; juce::int64 clock = 1000 * day;
    Server srv; auto cfg = [&] { Config c; c.fake = {}; c.repo = "test/repo"; c.api = srv.url(); c.current = "0.4.1"; c.timeoutMs = 1000; c.settings = dir.getChildFile("s" + juce::String(n) + ".json"); c.now = [&clock] { return clock; }; return c; };
    auto go = [](Checker& c) { const int r = c.rounds; c.windowOpened(); for (int i = 0; i < 1200 && c.rounds == r; ++i) juce::Thread::sleep(10); return c.rounds != r; };
    { srv.body = json("v0.5.0"); Checker a(cfg()); check(go(a) && a.notice() == "0.5.0" && a.page() == "https://github.com/test/repo/releases/tag/v0.5.0", "finds a new release; the page is on the configured repository");
      { const juce::ScopedLock k(srv.l); printf("---- the whole request\n%s----\n", srv.request.toRawUTF8()); }
      go(a); Checker b(cfg()); check(go(b) && b.notice() == "0.5.0" && srv.hits == 1, "a second window and a second host don't ask again but still show it");
      juce::String opened; auto c = cfg(); c.open = [&](const juce::String& u) { opened = u; }; Checker d(c); go(d); d.openPage(); check(opened == "https://github.com/test/repo/releases/tag/v0.5.0", "Download opens that page over https"); }
    { { Checker a(cfg()); go(a); a.dismiss(); check(a.notice().isEmpty(), "x hides it at once"); } Checker b(cfg()); go(b); check(b.notice().isEmpty(), "and for good");
      clock += day; srv.body = json("v0.10.0"); check(go(b) && srv.hits == 2 && b.notice() == "0.10.0", "a day later a newer version shows again"); }
    { ++n; srv.body = json("v0.4.1"); Checker a(cfg()); check(go(a) && a.notice().isEmpty(), "same version shows nothing"); }
    { ++n; srv.body = "<html>oops</html>"; Checker a(cfg()); const int h = srv.hits; check(go(a) && go(a) && a.notice().isEmpty() && srv.hits == h + 1, "bad answer: silent, no retry the same day"); }
    { ++n; srv.body = json("v0.5.0"); srv.status = 500; Checker a(cfg()); check(go(a) && a.notice().isEmpty(), "server error: silent"); srv.status = 200; }
    { ++n; auto c = cfg(); c.api = "http://127.0.0.1:1"; Checker a(c); check(go(a) && a.notice().isEmpty(), "nothing answers (offline): silent"); }
    { ++n; auto c = cfg(); const auto file = dir.getChildFile("a-file"); file.replaceWithText("x"); c.settings = file.getChildFile("x").getChildFile("s.json"); Checker a(c); const int h = srv.hits; check(go(a) && srv.hits == h, "settings can't be saved: doesn't ask"); }
    { ++n; auto c = cfg(); c.repo = ""; Checker a(c); const int h = srv.hits; a.windowOpened(); juce::Thread::sleep(300); check(a.requests == 0 && a.rounds == 0 && srv.hits == h && ! c.settings.exists() && a.page().isEmpty(), "no repository set: no request, no file"); }
    { ++n; auto c = cfg(); c.repo = ""; c.fake = "9.9.9"; Checker a(c); a.windowOpened(); check(a.notice() == "9.9.9" && a.requests == 0, "developer override"); a.dismiss(); check(a.notice().isEmpty() && ! c.settings.exists(), "which leaves no trace"); }
    { srv.hang = true; ++n; Checker a(cfg()); const auto t = juce::Time::getMillisecondCounter(); const bool done = go(a); const auto took = juce::Time::getMillisecondCounter() - t; printf("  gave up on a hanging server after %u ms\n", took);
      check(done && a.notice().isEmpty() && took < patience, "server hangs: gives up by itself"); }
    { Server h2; h2.hang = true; ++n; juce::uint32 worst = 0; for (int i = 0; i < 5; ++i) { auto c = cfg(); c.api = h2.url(); c.timeoutMs = 5000; clock += day; auto a = std::make_unique<Checker>(c); a->windowOpened(); juce::Thread::sleep(i * 60); const auto t = juce::Time::getMillisecondCounter(); a.reset(); worst = juce::jmax(worst, juce::Time::getMillisecondCounter() - t); } printf("  closing during a check took at most %u ms\n", worst); check(worst < 500, "closing during a check is safe and quick"); }
    dir.deleteRecursively(); printf("updates: %d failed\n", bad); return bad;
}
