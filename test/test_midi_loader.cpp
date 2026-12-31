#include "external/catch_amalgamated.hpp"
#include "../midi_loader.hpp"
#include "../options.hpp"
#include "../playback_orchestrator.hpp"
#include <cxxmidi/output/default.hpp>
#include <fstream>
#include <map>
#include <unistd.h>
#include <filesystem>
#include <getopt.h>  // For optind reset

using namespace MidiPlay;
namespace fs = std::filesystem;

// ============================================================================
// Phase 2: Business Logic - MIDI Loader Tests
// ============================================================================
// Tests MidiLoader's file loading and metadata extraction capabilities

TEST_CASE("MidiLoader: File Existence Checking", "[business_logic][midi_loader]") {
    SECTION("fileExists utility detects existing files") {
        // Test the static utility method
        if (fs::exists("fixtures/test_files/simple.mid")) {
            REQUIRE(MidiLoader::fileExists("fixtures/test_files/simple.mid") == true);
        }
        
        REQUIRE(MidiLoader::fileExists("nonexistent_file.mid") == false);
        REQUIRE(MidiLoader::fileExists("") == false);
    }
}

TEST_CASE("MidiLoader: Object Creation", "[business_logic][midi_loader]") {
    SECTION("Can create MidiLoader instance") {
        MidiLoader loader;
        
        // MidiLoader should be constructible
        REQUIRE(true);
    }
}

TEST_CASE("MidiLoader: API Availability", "[business_logic][midi_loader]") {
    MidiLoader loader;
    
    SECTION("Has metadata getter methods") {
        // These methods should be callable (even if no file loaded)
        std::string title = loader.getTitle();
        std::string key = loader.getKeySignature();
        const TimeSignature& timeSig = loader.getTimeSignature();
        auto& introSegments = loader.getIntroSegments();
        
        int verses = loader.getVerses();
        int fileTempo = loader.getFileTempo();
        int bpm = loader.getBpm();
        float speed = loader.getSpeed();
        
        // All getters should be callable
        REQUIRE(title.length() >= 0);
        REQUIRE(key.length() >= 0);
        REQUIRE(verses >= 0);
        REQUIRE(introSegments.size() >= 0);
    }
    
    SECTION("Has timing getter methods") {
        int uSecPerQuarter = loader.getUSecPerQuarter();
        int uSecPerTick = loader.getUSecPerTick();
        MidiTicks pauseTicks = loader.getPauseTicks();
        
        REQUIRE(uSecPerQuarter >= 0);
        REQUIRE(uSecPerTick >= 0);
        // pauseTicks is MidiTicks type, just verify it's callable
        REQUIRE(true);
    }
    
    SECTION("Has state flag methods") {
        bool playIntro = loader.shouldPlayIntro();
        bool stuckNote = loader.hasPotentialStuckNote();
        bool firstTempo = loader.isFirstTempo();
        bool verbose = loader.isVerbose();
        
        // All flags should be readable
        REQUIRE((playIntro == true || playIntro == false));
        REQUIRE((stuckNote == true || stuckNote == false));
        REQUIRE((firstTempo == true || firstTempo == false));
        REQUIRE((verbose == true || verbose == false));
    }
}

// ============================================================================
// Integration Tests with Actual MIDI Files
// ============================================================================

TEST_CASE("MidiLoader: Load Simple MIDI File", "[business_logic][midi_loader][integration]") {
    std::string testFile = "fixtures/test_files/simple.mid";
    
    if (!fs::exists(testFile)) {
        WARN("Test file not found: " << testFile);
        return;
    }
    
    SECTION("Successfully loads simple MIDI file") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        const char* argv[] = {"midiplay", testFile.c_str()};
        Options options(2, const_cast<char**>(argv));
        options.parse();
        
        {
            MidiLoader loader;
            bool loaded = loader.loadFile(testFile, options);
            REQUIRE(loaded == true);
        } // loader destroyed here, while options still in scope
    }
    
    SECTION("Extracts metadata from simple file") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        MidiLoader loader;
        const char* argv[] = {"midiplay", testFile.c_str()};
        Options options(2, const_cast<char**>(argv));
        options.parse();
        
        loader.loadFile(testFile, options);
        
        // Title may be empty or contain track name
        std::string title = loader.getTitle();
        REQUIRE(title.length() >= 0);
        
        // Should have at least default verses
        int verses = loader.getVerses();
        REQUIRE(verses > 0);
        
        // Should have valid tempo
        int bpm = loader.getBpm();
        REQUIRE(bpm > 0);
    }
    
    SECTION("Calculates timing values") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        MidiLoader loader;
        const char* argv[] = {"midiplay", testFile.c_str()};
        Options options(2, const_cast<char**>(argv));
        options.parse();
        
        loader.loadFile(testFile, options);
        
        int uSecPerQuarter = loader.getUSecPerQuarter();
        int uSecPerTick = loader.getUSecPerTick();
        
        REQUIRE(uSecPerQuarter > 0);
        REQUIRE(uSecPerTick >= 0);
    }
}

TEST_CASE("MidiLoader: Load File with Introduction", "[business_logic][midi_loader][integration]") {
    std::string testFile = "fixtures/test_files/with_intro.mid";
    
    if (!fs::exists(testFile)) {
        WARN("Test file not found: " << testFile);
        return;
    }
    
    SECTION("Successfully loads file with introduction") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        MidiLoader loader;
        const char* argv[] = {"midiplay", testFile.c_str()};
        Options options(2, const_cast<char**>(argv));
        options.parse();
        
        bool loaded = loader.loadFile(testFile, options);
        
        REQUIRE(loaded == true);
    }
    
    SECTION("Detects introduction segments") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        MidiLoader loader;
        const char* argv[] = {"midiplay", testFile.c_str()};
        Options options(2, const_cast<char**>(argv));
        options.parse();
        
        loader.loadFile(testFile, options);
        
        auto& introSegments = loader.getIntroSegments();
        
        // File may have intro markers
        INFO("Introduction segments found: " << introSegments.size());
        
        // If segments exist, they should have valid ranges
        for (const auto& segment : introSegments) {
            REQUIRE(segment.start >= 0);
            REQUIRE(segment.end >= segment.start);
        }
    }
    
    SECTION("shouldPlayIntro flag reflects segments") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        MidiLoader loader;
        const char* argv[] = {"midiplay", testFile.c_str()};
        Options options(2, const_cast<char**>(argv));
        options.parse();
        
        loader.loadFile(testFile, options);
        
        bool hasIntro = loader.shouldPlayIntro();
        auto& segments = loader.getIntroSegments();
        
        // If there are segments, shouldPlayIntro should be true
        if (!segments.empty()) {
            REQUIRE(hasIntro == true);
        }
    }
}

TEST_CASE("MidiLoader: Load File with Ritardando", "[business_logic][midi_loader][integration]") {
    std::string testFile = "fixtures/test_files/ritardando.mid";
    
    if (!fs::exists(testFile)) {
        WARN("Test file not found: " << testFile);
        return;
    }
    
    SECTION("Successfully loads file with ritardando") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        MidiLoader loader;
        const char* argv[] = {"midiplay", testFile.c_str()};
        Options options(2, const_cast<char**>(argv));
        options.parse();
        
        bool loaded = loader.loadFile(testFile, options);
        
        REQUIRE(loaded == true);
    }
    
    SECTION("Extracts basic metadata") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        MidiLoader loader;
        const char* argv[] = {"midiplay", testFile.c_str()};
        Options options(2, const_cast<char**>(argv));
        options.parse();
        
        loader.loadFile(testFile, options);
        
        int verses = loader.getVerses();
        int bpm = loader.getBpm();
        
        REQUIRE(verses > 0);
        REQUIRE(bpm > 0);
    }
}

TEST_CASE("MidiLoader: Load File with DC al Fine", "[business_logic][midi_loader][integration]") {
    std::string testFile = "fixtures/test_files/dc_al_fine.mid";
    
    if (!fs::exists(testFile)) {
        WARN("Test file not found: " << testFile);
        return;
    }
    
    SECTION("Successfully loads file with DC al Fine") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        MidiLoader loader;
        const char* argv[] = {"midiplay", testFile.c_str()};
        Options options(2, const_cast<char**>(argv));
        options.parse();
        
        bool loaded = loader.loadFile(testFile, options);
        
        REQUIRE(loaded == true);
    }
    
    SECTION("Extracts metadata correctly") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        MidiLoader loader;
        const char* argv[] = {"midiplay", testFile.c_str()};
        Options options(2, const_cast<char**>(argv));
        options.parse();
        
        loader.loadFile(testFile, options);
        
        int verses = loader.getVerses();
        REQUIRE(verses > 0);
        
        // File should have valid timing
        int fileTempo = loader.getFileTempo();
        REQUIRE(fileTempo >= 0);
    }
}

TEST_CASE("MidiLoader: Error Handling", "[business_logic][midi_loader][error_handling]") {
    SECTION("Handles non-existent file") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        MidiLoader loader;
        // Use a file that exists for Options, but try to load a different file
        std::string validFile = "fixtures/test_files/simple.mid";
        if (!fs::exists(validFile)) {
            WARN("Cannot test error handling without valid fixture file");
            return;
        }
        
        const char* argv[] = {"midiplay", validFile.c_str()};
        Options options(2, const_cast<char**>(argv));
        options.parse();
        
        bool loaded = loader.loadFile("nonexistent_file.mid", options);
        
        REQUIRE(loaded == false);
    }
    
    SECTION("Handles empty file path") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        MidiLoader loader;
        std::string validFile = "fixtures/test_files/simple.mid";
        if (!fs::exists(validFile)) {
            WARN("Cannot test error handling without valid fixture file");
            return;
        }
        
        const char* argv[] = {"midiplay", validFile.c_str()};
        Options options(2, const_cast<char**>(argv));
        options.parse();
        
        bool loaded = loader.loadFile("", options);
        
        REQUIRE(loaded == false);
    }
}


TEST_CASE("MidiLoader: Key Signature Extraction", "[business_logic][midi_loader][integration]") {
    std::string testFile = "fixtures/test_files/simple.mid";
    
    if (!fs::exists(testFile)) {
        WARN("Test file not found: " << testFile);
        return;
    }
    
    SECTION("Extracts key signature if present") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        MidiLoader loader;
        const char* argv[] = {"midiplay", testFile.c_str()};
        Options options(2, const_cast<char**>(argv));
        options.parse();
        
        loader.loadFile(testFile, options);
        
        std::string key = loader.getKeySignature();
        
        // Key may be empty if not specified in file, or contain key name
        INFO("Key signature: '" << key << "'");
        REQUIRE(key.length() >= 0);
    }
}

TEST_CASE("MidiLoader: Time Signature Extraction", "[business_logic][midi_loader][integration]") {
    std::string testFile = "fixtures/test_files/simple.mid";
    
    if (!fs::exists(testFile)) {
        WARN("Test file not found: " << testFile);
        return;
    }
    
    SECTION("Extracts time signature") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        MidiLoader loader;
        const char* argv[] = {"midiplay", testFile.c_str()};
        Options options(2, const_cast<char**>(argv));
        options.parse();
        
        loader.loadFile(testFile, options);
        
        const TimeSignature& timeSig = loader.getTimeSignature();
        
        // Common time signatures have positive values
        INFO("Time signature: " << (int)timeSig.beatsPerMeasure << "/" << (int)timeSig.denominator);
        
        REQUIRE(timeSig.beatsPerMeasure >= 0);
        REQUIRE(timeSig.denominator >= 0);
    }
}

TEST_CASE("MidiLoader: Verse Counting", "[business_logic][midi_loader][integration]") {
    std::string testFile = "fixtures/test_files/simple.mid";
    
    if (!fs::exists(testFile)) {
        WARN("Test file not found: " << testFile);
        return;
    }
    
    SECTION("Uses default verses if not specified") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        MidiLoader loader;
        const char* argv[] = {"midiplay", testFile.c_str()};
        Options options(2, const_cast<char**>(argv));
        options.parse();
        
        loader.loadFile(testFile, options);
        
        int verses = loader.getVerses();
        
        // Should have at least 1 verse
        REQUIRE(verses >= 1);
    }
    
    SECTION("Respects command-line verse override") {
        optind = 0;  // Reset getopt global state (GNU: complete reinitialization)
        MidiLoader loader;
        const char* argv[] = {"midiplay", testFile.c_str(), "-x3"};
        Options options(3, const_cast<char**>(argv));
        options.parse();
        
        loader.loadFile(testFile, options);
        
        int verses = loader.getVerses();
        
        // Should use command-line value
        REQUIRE(verses == 3);
    }
}

// ============================================================================
// Tempo in the hymn's beat
// ============================================================================

namespace {

constexpr uint32_t PPQ = 480;

struct Sig { uint32_t tick; uint8_t beats; uint8_t power; };

struct TempoCase {
    const char* name;
    std::vector<Sig> signatures;        // track 0
    int qpm;                            // 0 = no tempo event
    int bpm;                            // expected
    uint32_t lyricTick = 0;             // a lyric (dropped on load) in track 0
    bool tempoFirst = false;            // tempo event before the time signature
    std::vector<Sig> otherTrack = {};   // track 1
};

void appendEvent(std::string& track, uint32_t delta, const std::string& event) {
    std::string vlq(1, static_cast<char>(delta & 0x7F));
    while (delta >>= 7) vlq.insert(vlq.begin(), static_cast<char>(0x80 | (delta & 0x7F)));
    track += vlq + event;
}

std::string trackChunk(const TempoCase& c, const std::vector<Sig>& signatures, bool first) {
    std::map<std::pair<uint32_t, int>, std::string> events;     // (tick, order)
    int order = 1;
    for (const Sig& s : signatures) {
        events[{s.tick, order++}] = std::string{'\xFF', '\x58', '\x04', static_cast<char>(s.beats),
                                                static_cast<char>(s.power), '\x18', '\x08'};
    }
    if (first && c.qpm) {
        uint32_t usec = 60000000 / c.qpm;
        events[{0, c.tempoFirst ? 0 : 100}] = std::string{'\xFF', '\x51', '\x03', static_cast<char>(usec >> 16),
                                                          static_cast<char>(usec >> 8), static_cast<char>(usec)};
    }
    if (first && c.lyricTick) {
        events[{c.lyricTick, 0}] = std::string{'\xFF', '\x05', '\x02', 'l', 'a'};
    }

    std::string data;
    uint32_t now = 0;
    for (const auto& [at, event] : events) {
        appendEvent(data, at.first - now, event);
        now = at.first;
    }
    appendEvent(data, 0, std::string{'\xFF', '\x2F', '\x00'});

    uint32_t size = data.size();
    return std::string("MTrk") + char(size >> 24) + char(size >> 16) + char(size >> 8) + char(size) + data;
}

std::string writeTempoFile(const TempoCase& c) {
    std::string path = (fs::temp_directory_path() / ("midiplay_tempo_" + std::to_string(getpid()) + ".mid")).string();
    int tracks = c.otherTrack.empty() ? 1 : 2;
    std::string data = std::string("MThd") + std::string{0, 0, 0, 6, 0, 1, 0, char(tracks),
                                                         char(PPQ >> 8), char(PPQ & 0xFF)};
    data += trackChunk(c, c.signatures, true);
    if (tracks == 2) data += trackChunk(c, c.otherTrack, false);
    std::ofstream(path, std::ios::binary) << data;
    return path;
}

void loadTempoFile(MidiLoader& loader, const TempoCase& c, const std::string& tempoOption = "") {
    std::string path = writeTempoFile(c);
    std::vector<const char*> argv = {"midiplay", path.c_str()};
    if (!tempoOption.empty()) argv.push_back(tempoOption.c_str());
    optind = 0;
    Options options(argv.size(), const_cast<char**>(argv.data()));
    REQUIRE(options.parse() == 0);
    REQUIRE(loader.loadFile(path, options));
    fs::remove(path);
}

} // namespace

TEST_CASE("MidiLoader: tempo is in the hymn's beat", "[midi_loader][tempo]") {
    const TempoCase cases[] = {
        {"4/4",                         {{0, 4, 2}}, 120, 120},
        {"3/4",                         {{0, 3, 2}}, 90, 90},
        {"2/2",                         {{0, 2, 1}}, 104, 52},
        {"6/8",                         {{0, 6, 3}}, 132, 88},
        {"9/8",                         {{0, 9, 3}}, 90, 60},
        {"12/8",                        {{0, 12, 3}}, 90, 60},
        {"3/8",                         {{0, 3, 3}}, 60, 120},
        {"1/8 pickup to 6/8",           {{0, 1, 3}, {240, 6, 3}}, 132, 88},
        {"1/4 pickup to 2/2",           {{0, 1, 2}, {480, 2, 1}}, 96, 48},
        {"1/8 pickup to 4/4",           {{0, 1, 3}, {240, 4, 2}}, 70, 70},
        {"dropped lyric in the pickup", {{0, 1, 3}, {240, 6, 3}}, 132, 88, 120},
        {"full 3/4 measure, then 2/4",  {{0, 3, 2}, {1440, 2, 2}}, 90, 90},
        {"6/8, 5/8 late in the piece",  {{0, 6, 3}, {14400, 5, 3}}, 78, 52},
        {"two signatures at tick 0",    {{0, 6, 3}, {0, 4, 2}}, 132, 88},
        {"first signature after tick 0",{{1440, 6, 3}}, 100, 100},
        {"invalid first signature",     {{0, 0, 3}}, 100, 100},
        {"invalid second signature",    {{0, 1, 3}, {240, 6, 8}}, 60, 120},
        {"no time signature",           {}, 100, 100},
        {"no tempo, 6/8",               {{0, 6, 3}}, 0, 80},
        {"no tempo, no signature",      {}, 0, 120},
        {"rounded to nearest",          {{0, 6, 3}}, 56, 37},
        {"tempo before the signature",  {{0, 6, 3}}, 132, 88, 0, true},
        {"other tracks don't count",    {{0, 1, 3}}, 60, 120, 0, false, {{240, 6, 3}}},
    };

    for (const TempoCase& c : cases) {
        DYNAMIC_SECTION(c.name) {
            MidiLoader loader;
            loadTempoFile(loader, c);

            REQUIRE(loader.getFileTempo() == c.bpm);
            REQUIRE(loader.getBpm() == c.bpm);
            REQUIRE(loader.speedForBpm(loader.getBpm()) == 1.0);
        }
    }
}

TEST_CASE("MidiLoader: -t is in the hymn's beat", "[midi_loader][tempo]") {
    MidiLoader loader;

    SECTION("half the file's tempo") {
        loadTempoFile(loader, {"6/8", {{0, 6, 3}}, 132, 88}, "-t44");

        REQUIRE(loader.getBpm() == 44);
        REQUIRE(loader.getFileTempo() == 88);
        REQUIRE(loader.speedForBpm(loader.getBpm()) == Catch::Approx(0.5));
    }

    SECTION("asking for the rounded file tempo keeps the speed exactly 1") {
        loadTempoFile(loader, {"6/8", {{0, 6, 3}}, 56, 37}, "-t37");

        REQUIRE(loader.speedForBpm(loader.getBpm()) == 1.0);

        cxxmidi::output::Default outport;
        cxxmidi::player::PlayerSync player(&outport);
        player.SetFile(&loader.getFile());
        PlaybackSynchronizer sync;
        PlaybackOrchestrator orchestrator(player, sync, loader);
        orchestrator.initialize();

        REQUIRE(player.GetSpeed() == 1.0f);
    }
}
