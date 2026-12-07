// Dev ROM event log and automatic checks: see sb_devlog.h for the grammar and the API.
// Nothing in this file exists in the normal build.
#ifdef SB_DEV

#include "sb_devlog.h"

#include "bn_bg_maps.h"
#include "bn_bg_tiles.h"
#include "bn_bgs.h"
#include "bn_core.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_sprite_affine_mats.h"
#include "bn_sprite_palettes.h"
#include "bn_sprite_ptr.h"
#include "bn_sprite_tiles.h"
#include "bn_sprites.h"
#include "bn_string.h"

#include "sb_characters.h"
#include "sb_dev.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"

#ifdef SB_DEVLOG_SELFTEST
    #include "bn_optional.h"
    #include "bn_sram.h"
    #include "sb_core.h"
    #include "sb_text.h"
#endif

// Fallback so this file links on its own; sb_dev.cpp (dev menu core) provides the real one.
namespace sb::dev
{
    [[gnu::weak]] bool verbose_log_enabled()
    {
        return false;
    }
}

namespace sb::devlog
{
    namespace
    {
        // ---------------------------------------------------------------------------------------- thresholds
        // Measured baselines (2026-12-04): map walking CPU 0.71-0.79, text boxes up to ~0.98, map sprite palettes
        // 15-16/16. Building a scene takes a few slow frames (CPU > 1): those must not count.
        // Busy: a whole second at 0.99+ of a frame without dropping (text boxes sit up to ~0.98, so 0.97 would be
        // noise). Dropped frames (> 1) count as busy too.
        const bn::fixed CPU_BUSY = 0.99;        // "busy" frame ...
        constexpr int CPU_BUSY_FRAMES = 60;     // ... this many in a row = FAIL cpu sustained
        constexpr int STEADY_AFTER = 30;        // frames after a scene starts before dropped frames count
        // Single dropped frames are normal here (opening a text box costs 1.1-1.3 frames, the map drops one every
        // second or so while you mash through boxes), so only a run of them is a failure: half the frames of
        // ~1/4 s dropped (the game visibly running at 30 fps).
        constexpr int STUTTER_DROPS = 8;        // this many frames with a missed refresh ...
        constexpr int STUTTER_WINDOW = 16;      // ... within this many frames = FAIL cpu stutter
        constexpr int SPRITES_WARN = 120;       // of 128
        constexpr int PALETTES_FULL = 16;       // of 16
        constexpr int DRAW_ORDER_LINES = 4;     // CHECK FAIL draw_order lines per scene
        constexpr int DRAW_ORDER_GAP_PAIRS = 8; // CHECK WARN draw_order_gap lines per scene (one per pair)
        constexpr int MAX_DEPTH = 4;

        // Ornament progress records (sb_progress.cpp): slot 21 = earned tiers (2 bits per game), slot 22 = awarded
        // tiers (bits 0-13), intro (14), ending (15), presents (16-20), snowmen (21-28).
        constexpr int EARNED_SLOT = record_slot::PROGRESS_EARNED;
        constexpr int STATE_SLOT = record_slot::PROGRESS_STATE;
        constexpr int STATE_USED_BITS = 29;
        constexpr int KING_SLOT = record_slot::FISHING_KING;    // King bait bit 0, times caught bits 1-8 (0018),
        constexpr int KING_USED_BITS = 13;                      //   the trophy's catcher + 1 bits 9-12 (0037)

        struct counts
        {
            int sprites = 0;
            int palettes = 0;
            int sprite_tiles = 0;
            int bg_tiles = 0;
            int bg_cells = 0;
            int affine = 0;
            int bgs = 0;
        };

        counts take_counts()
        {
            counts result;
            result.sprites = bn::sprites::used_items_count();
            result.palettes = (bn::sprite_palettes::used_colors_count() + 15) / 16;
            result.sprite_tiles = bn::sprite_tiles::used_tiles_count();
            result.bg_tiles = bn::bg_tiles::used_tiles_count();
            result.bg_cells = bn::bg_maps::used_cells_count();
            result.affine = bn::sprite_affine_mats::used_count();
            result.bgs = bn::bgs::used_items_count();
            return result;
        }

        using line = bn::string<200>;

        void append_change(line& text, const char* what, int before, int after)
        {
            if(after > before)
            {
                text.append(" ");
                text.append(what);
                text.append(" ");
                text.append(bn::to_string<8>(before));
                text.append("->");
                text.append(bn::to_string<8>(after));
            }
        }

        // Returns true if nothing grew. `full`: also the tiles and BG counts (only valid a frame after freeing).
        bool compare_counts(const char* name, const counts& before, const counts& after, bool full)
        {
            line text;
            append_change(text, "sprites", before.sprites, after.sprites);
            append_change(text, "palettes", before.palettes, after.palettes);
            append_change(text, "affine", before.affine, after.affine);

            if(full)
            {
                append_change(text, "sprite_tiles", before.sprite_tiles, after.sprite_tiles);
                append_change(text, "bg_tiles", before.bg_tiles, after.bg_tiles);
                append_change(text, "bg_cells", before.bg_cells, after.bg_cells);
                append_change(text, "bgs", before.bgs, after.bgs);
            }

            if(! text.empty())
            {
                BN_LOG("CHECK FAIL leak ", name, text);
                return false;
            }

            return true;
        }

        // ----------------------------------------------------------------------------------------- scene state
        bn::string<23> g_scene("boot");
        int g_scene_frames = 0;
        bool g_toast = false;

        struct scene_stats
        {
            counts peak;
            bn::fixed cpu_peak;
            int busy_run = 0;
            int longest_busy = 0;
            int drops = 0;
            int recent_drops[STUTTER_DROPS] = {};   // frame numbers of the last dropped frames (steady play)
            int recent_count = 0;
            bool warned_palettes = false;
            bool warned_sprites = false;
            bool failed_busy = false;
            bool failed_stutter = false;
            int draw_order_lines = 0;           // CHECK FAIL draw_order lines (real failures only)
            int gap_pairs = 0;                  // CHECK WARN draw_order_gap pairs logged (each pair once)
            const char* gap_front[DRAW_ORDER_GAP_PAIRS] = {};
            const char* gap_back[DRAW_ORDER_GAP_PAIRS] = {};
            bool gap_overflow = false;
            int depth_lines = 0;                // CHECK FAIL draw_order_map lines
            const char* depth_name = nullptr;   // ... and the last one, so someone standing still logs it once
            int depth_x = -1, depth_y = -1;
        };

        scene_stats g_stats;

        struct open_scene
        {
            const char* name;
            bn::string<23> outer;
            counts base;
            bool toast;
        };

        open_scene g_stack[MAX_DEPTH];
        int g_depth = 0;

        bool g_check_pending = false;
        open_scene g_pending;

        void log_scene_stats()
        {
            const counts& p = g_stats.peak;
            BN_LOG("STAT scene ", g_scene, " frames ", g_scene_frames, " sprites ", p.sprites, "/128 palettes ",
                   p.palettes, "/16 sprite_tiles ", p.sprite_tiles, "/1024 affine ", p.affine, "/32 bg_tiles ",
                   p.bg_tiles, "/2048 bg_cells ", p.bg_cells, " bgs ", p.bgs, " cpu ", g_stats.cpu_peak,
                   " drops ", g_stats.drops, " busy_run ", g_stats.longest_busy);
        }

        void run_pending_check()
        {
            if(! g_check_pending)
            {
                return;
            }

            g_check_pending = false;

            if(g_pending.toast || g_toast)
            {
                if(verbose())
                {
                    BN_LOG("STAT leak ", g_pending.name, " skipped (music notice on screen)");
                }

                return;
            }

            counts now = take_counts();

            if(compare_counts(g_pending.name, g_pending.base, now, true) && verbose())
            {
                BN_LOG("STAT leak ", g_pending.name, " ok: sprites ", now.sprites, " palettes ", now.palettes,
                       " sprite_tiles ", now.sprite_tiles, " bg_tiles ", now.bg_tiles, " bgs ", now.bgs);
            }
        }

        // A pending check whose frame hasn't come yet: let Butano free its VRAM now.
        void flush_pending_check()
        {
            if(g_check_pending)
            {
                bn::core::update();
                run_pending_check();
            }
        }

        void track_limits()
        {
            ++g_scene_frames;
            counts now = take_counts();
            counts& peak = g_stats.peak;
            peak.sprites = bn::max(peak.sprites, now.sprites);
            peak.palettes = bn::max(peak.palettes, now.palettes);
            peak.sprite_tiles = bn::max(peak.sprite_tiles, now.sprite_tiles);
            peak.bg_tiles = bn::max(peak.bg_tiles, now.bg_tiles);
            peak.bg_cells = bn::max(peak.bg_cells, now.bg_cells);
            peak.affine = bn::max(peak.affine, now.affine);
            peak.bgs = bn::max(peak.bgs, now.bgs);

            if(now.palettes >= PALETTES_FULL && ! g_stats.warned_palettes)
            {
                g_stats.warned_palettes = true;
                BN_LOG("CHECK WARN palettes full ", g_scene);
            }

            if(now.sprites >= SPRITES_WARN && ! g_stats.warned_sprites)
            {
                g_stats.warned_sprites = true;
                BN_LOG("CHECK WARN sprites ", g_scene, " ", now.sprites, "/128");
            }

            bn::fixed cpu = bn::core::last_cpu_usage();
            bool steady = g_scene_frames > STEADY_AFTER;

            if(cpu >= CPU_BUSY)
            {
                ++g_stats.busy_run;

                if(g_stats.busy_run >= CPU_BUSY_FRAMES && ! g_stats.failed_busy)
                {
                    g_stats.failed_busy = true;
                    BN_LOG("CHECK FAIL cpu ", g_scene, " sustained ", g_stats.busy_run, " frames >= 0.99",
                           " (last ", cpu, ")");
                }
            }
            else
            {
                g_stats.busy_run = 0;
            }

            g_stats.longest_busy = bn::max(g_stats.longest_busy, g_stats.busy_run);

            if(steady && bn::core::last_missed_frames() == 0)
            {
                g_stats.cpu_peak = bn::max(g_stats.cpu_peak, cpu);    // the busiest frame that made it in time
            }

            if(steady && bn::core::last_missed_frames() > 0)
            {
                ++g_stats.drops;
                int frame = g_scene_frames;

                if(verbose())
                {
                    BN_LOG("STAT drop ", g_scene, " f", frame, " missed ", bn::core::last_missed_frames(), " cpu ",
                           cpu);
                }
                int& count = g_stats.recent_count;

                if(count < STUTTER_DROPS)
                {
                    g_stats.recent_drops[count++] = frame;
                }
                else
                {
                    for(int i = 1; i < STUTTER_DROPS; ++i)
                    {
                        g_stats.recent_drops[i - 1] = g_stats.recent_drops[i];
                    }

                    g_stats.recent_drops[STUTTER_DROPS - 1] = frame;
                }

                if(count == STUTTER_DROPS && frame - g_stats.recent_drops[0] < STUTTER_WINDOW &&
                   ! g_stats.failed_stutter)
                {
                    g_stats.failed_stutter = true;
                    BN_LOG("CHECK FAIL cpu ", g_scene, " stutter ", STUTTER_DROPS, " dropped frames in ",
                           frame - g_stats.recent_drops[0] + 1);
                }
            }
        }

        // Progress: the last inconsistent state logged (so a broken state isn't logged at every save).
        int g_bad_earned = -1;
        int g_bad_state = -1;
        int g_bad_king = -1;
        int g_bad_malong = -1;
        int g_bad_skis = -1;
        int g_bad_bells = -1;

        bool same_text(const char* a, const char* b)
        {
            return bn::string_view(a) == bn::string_view(b);
        }
    }

    bool verbose()
    {
#ifdef SB_DEVLOG_VERBOSE
        return true;        // make ... USERFLAGS="-DSB_DEV -DSB_DEVLOG_VERBOSE": verbose without the dev menu
#else
        return sb::dev::verbose_log_enabled();
#endif
    }

    void scene(const char* name)
    {
        if(same_text(g_scene.c_str(), name))
        {
            return;
        }

        if(verbose())
        {
            log_scene_stats();
        }

        g_scene = bn::string_view(name).substr(0, 23);
        g_scene_frames = 0;
        g_stats = scene_stats();
        BN_LOG("EV scene ", name);
    }

    const char* current_scene()
    {
        return g_scene.c_str();
    }

    const char* game_scene_name(int game_id)
    {
        static constexpr const char* names[] = { "game:0", "game:1", "game:2", "game:3", "game:4", "game:5",
                                                 "game:6", "game:7" };
        return game_id >= 0 && game_id < 8 ? names[game_id] : "game:?";
    }

    void scene_begin(const char* name)
    {
        flush_pending_check();

        if(g_depth >= MAX_DEPTH)
        {
            BN_LOG("CHECK FAIL devlog scene_begin ", name, " nested more than ", MAX_DEPTH, " deep");
            return;
        }

        open_scene& entry = g_stack[g_depth++];
        entry.name = name;
        entry.outer = g_scene;
        entry.base = take_counts();
        entry.toast = g_toast;
        scene(name);
    }

    void scene_end()
    {
        flush_pending_check();

        if(g_depth <= 0)
        {
            BN_LOG("CHECK FAIL devlog scene_end without scene_begin (", g_scene, ")");
            return;
        }

        g_pending = g_stack[--g_depth];
        g_check_pending = true;
        scene(g_pending.outer.c_str());
    }

    leak_guard::leak_guard(const char* name) :
        _name(name),
        _sprites(bn::sprites::used_items_count()),
        _palettes((bn::sprite_palettes::used_colors_count() + 15) / 16),
        _affine(bn::sprite_affine_mats::used_count()),
        _toast(g_toast)
    {
    }

    leak_guard::~leak_guard()
    {
        if(_toast || g_toast)
        {
            return;
        }

        counts before;
        before.sprites = _sprites;
        before.palettes = _palettes;
        before.affine = _affine;
        counts now = take_counts();
        compare_counts(_name, before, now, false);
    }

    bool check_draw_order(const char* a_name, int a_y, int a_bg_priority, int a_z_order,
                          const char* b_name, int b_y, int b_bg_priority, int b_z_order)
    {
        if(a_y == b_y)
        {
            return true;
        }

        bool tie = a_bg_priority == b_bg_priority && a_z_order == b_z_order;
        bool a_in_front = a_bg_priority < b_bg_priority || (a_bg_priority == b_bg_priority && a_z_order < b_z_order);
        bool a_lower = a_y > b_y;

        if(! tie && a_in_front == a_lower)
        {
            return true;
        }

        // Name the one drawn in front first ("over"); for a tie, the lower one first.
        bool a_first = tie ? a_lower : a_in_front;
        const char* first = a_first ? a_name : b_name;
        const char* second = a_first ? b_name : a_name;
        int fy = a_first ? a_y : b_y, fp = a_first ? a_bg_priority : b_bg_priority;
        int fz = a_first ? a_z_order : b_z_order;
        int sy = a_first ? b_y : a_y, sp = a_first ? b_bg_priority : a_bg_priority;
        int sz = a_first ? b_z_order : a_z_order;

        if(fp != sp)
        {
            // Different BG priorities: one of the two is behind the top layer (a roof, tree or lamp) and the
            // other isn't. That's the known, accepted draw-order gap from #52 (people on different BG
            // priorities can't be sorted against each other), so it's a warning, not a bug, and clean play
            // (the tour) stays free of CHECK FAIL lines. It repeats every frame while the two stand there, so
            // each pair is logged once per scene, with its own budget (it never uses up the FAIL lines below).
            for(int i = 0; i < g_stats.gap_pairs; ++i)
            {
                if(same_text(g_stats.gap_front[i], first) && same_text(g_stats.gap_back[i], second))
                {
                    return false;
                }
            }

            if(g_stats.gap_pairs < DRAW_ORDER_GAP_PAIRS)
            {
                g_stats.gap_front[g_stats.gap_pairs] = first;
                g_stats.gap_back[g_stats.gap_pairs] = second;
                ++g_stats.gap_pairs;
                BN_LOG("CHECK WARN draw_order_gap ", g_scene, " ", first, "(y", fy, ",p", fp, ",z", fz, ") over ",
                       second, "(y", sy, ",p", sp, ",z", sz, ")");
            }
            else if(! g_stats.gap_overflow)
            {
                g_stats.gap_overflow = true;
                BN_LOG("CHECK WARN draw_order_gap ", g_scene, " more pairs not shown");
            }

            return false;
        }

        // Same priority but the wrong z order (or a tie): a real bug.
        if(g_stats.draw_order_lines < DRAW_ORDER_LINES)
        {
            BN_LOG("CHECK FAIL draw_order ", g_scene, " ", first, "(y", fy, ",p", fp, ",z", fz, ")",
                   tie ? " tie " : " over ", second, "(y", sy, ",p", sp, ",z", sz, ")");
        }
        else if(g_stats.draw_order_lines == DRAW_ORDER_LINES)
        {
            BN_LOG("CHECK WARN draw_order ", g_scene, " more failures not shown");
        }

        ++g_stats.draw_order_lines;
        return false;
    }

    bool check_draw_order(const char* a_name, const bn::sprite_ptr& a, const char* b_name, const bn::sprite_ptr& b)
    {
        if(&a == &b || ! a.visible() || ! b.visible() || bn::abs(a.x() - b.x()) >= 16 ||
           bn::abs(a.y() - b.y()) >= 32)
        {
            return true;
        }

        return check_draw_order(a_name, a.y().round_integer(), a.bg_priority(), a.z_order(),
                                b_name, b.y().round_integer(), b.bg_priority(), b.z_order());
    }

    bool check_depth(const char* name, int x, int feet, bool drawn_behind, bool want_behind)
    {
        if(drawn_behind == want_behind)
        {
            return true;
        }

        if(g_stats.depth_name && same_text(g_stats.depth_name, name) && g_stats.depth_x == x && g_stats.depth_y == feet)
        {
            return false;
        }

        g_stats.depth_name = name;
        g_stats.depth_x = x;
        g_stats.depth_y = feet;

        if(g_stats.depth_lines < DRAW_ORDER_LINES)
        {
            BN_LOG("CHECK FAIL draw_order_map ", g_scene, " ", name, " at ", x, ",", feet, " (cell ", (x - 8) / 16,
                   ",", (feet - 16) / 16, ") drawn ", drawn_behind ? "behind" : "in front of", " the top layer, want ",
                   want_behind ? "behind" : "in front");
        }
        else if(g_stats.depth_lines == DRAW_ORDER_LINES)
        {
            BN_LOG("CHECK WARN draw_order_map ", g_scene, " more failures not shown");
        }

        ++g_stats.depth_lines;
        return false;
    }

#ifdef SB_DEVLOG_SELFTEST
    namespace
    {
        // make ... USERFLAGS="-DSB_DEV -DSB_DEVLOG_SELFTEST" (with a scratch save: it writes the save): on the
        // first frame, makes every check fire once on purpose, then carries on. Expected lines are announced
        // with "SELFTEST expect <check>" before each one.
        bool g_in_selftest = false;

        void spin_until(bn::fixed cpu)
        {
            while(bn::core::current_cpu_usage() < cpu)
            {
            }
        }

        void selftest()
        {
            BN_LOG("SELFTEST start");
            bn::optional<label> leaked;

            BN_LOG("SELFTEST expect leak selftest_scene");
            scene_begin("selftest_scene");
            leaked.emplace();
            leaked->set(0, 0, "LEAK");
            scene_end();
            sb::update();
            leaked.reset();
            sb::update();

            BN_LOG("SELFTEST expect leak selftest_guard");
            {
                leak_guard guard("selftest_guard");
                leaked.emplace();
                leaked->set(0, 0, "LEAK");
            }
            leaked.reset();

            BN_LOG("SELFTEST expect nothing (a clean scene and guard)");
            scene_begin("selftest_clean");
            {
                leak_guard guard("selftest_clean_guard");
                label shown;
                shown.set(0, 0, "OK");
                sb::update();
            }
            scene_end();
            sb::update();

            BN_LOG("SELFTEST expect draw_order x3 (higher in front, tie, top-layer gap)");
            check_draw_order("a", 10, 2, -1, "b", 20, 2, 1);
            check_draw_order("a", 10, 2, 0, "b", 20, 2, 0);
            check_draw_order("behind_tree", 30, 3, -1, "npc", 20, 2, 0);
            check_draw_order("ok_low", 30, 2, -1, "ok_high", 20, 2, 1);    // right: no line

            BN_LOG("SELFTEST expect draw_order_gap once (a pair repeated 6 times), then draw_order (own budget)");

            for(int i = 0; i < DRAW_ORDER_LINES + 2; ++i)
            {
                check_draw_order("gap_a", 30, 3, -1, "gap_b", 20, 2, 0);
            }

            check_draw_order("c", 10, 2, -1, "d", 20, 2, 1);

            BN_LOG("SELFTEST expect draw_order_map once (a person standing still, checked 3 times)");

            for(int i = 0; i < 3; ++i)
            {
                check_depth("selftest", 392, 192, false, true);
            }

            BN_LOG("SELFTEST expect locked 2 2 (Hard sled, if not open)");
            check_level_open(GAME_SLED, 2);

            BN_LOG("SELFTEST expect progress ending_seen... (ending flag without the gold)");
            int old_state = extra_score(STATE_SLOT);
            set_extra_score(STATE_SLOT, old_state | (1 << 15));
            check_progress();
            set_extra_score(STATE_SLOT, old_state);
            check_progress();

            BN_LOG("SELFTEST expect save slot<n> tag/checksum (the newer copy spoiled), then EV save fail");
            {
                // The next write goes to the older copy and checks the other one: spoil the newer copy's tag.
                // The copies are at SRAM offsets 0 and 1024, each starting with the 8-byte tag and the sequence.
                set_extra_score(STATE_SLOT, old_state ^ 1);          // a write, so both copies are current
                int seq0 = 0, seq1 = 0;
                bn::sram::read_offset(seq0, 8);
                bn::sram::read_offset(seq1, 1024 + 8);
                char spoiled = 'X';
                bn::sram::write_offset(spoiled, seq0 > seq1 ? 0 : 1024);    // the newer copy
                set_extra_score(STATE_SLOT, old_state);              // writes the older copy: checks the spoiled one
                set_extra_score(STATE_SLOT, old_state ^ 1);          // rewrites the spoiled copy (clean again)
                set_extra_score(STATE_SLOT, old_state);
            }

            BN_LOG("SELFTEST expect WARN save slot<n> invalid, using slot<m> (save_init with the newer copy spoiled)");
            {
                int seq0 = 0, seq1 = 0;
                bn::sram::read_offset(seq0, 8);
                bn::sram::read_offset(seq1, 1024 + 8);
                char spoiled = 'X';
                bn::sram::write_offset(spoiled, seq0 > seq1 ? 0 : 1024);
                save_init();                                         // falls back to the older copy (old_state ^ 1)
                set_extra_score(STATE_SLOT, old_state);              // rewrites the spoiled copy (clean again)
            }

            BN_LOG("SELFTEST expect cpu selftest_stutter stutter");
            scene("selftest_stutter");

            for(int i = 0; i < STEADY_AFTER + 2; ++i)
            {
                sb::update();
            }

            for(int i = 0; i < STUTTER_DROPS; ++i)
            {
                spin_until(bn::fixed(1.3));
                sb::update();
                sb::update();
            }

            // Spinning to 0.995 runs a little past the frame now and then, so this also fires the stutter check.
            BN_LOG("SELFTEST expect cpu selftest_busy stutter, then cpu selftest_busy sustained");
            scene("selftest_busy");

            for(int i = 0; i < CPU_BUSY_FRAMES + 2; ++i)
            {
                spin_until(bn::fixed(0.995));
                sb::update();
            }

            scene("boot");
            BN_LOG("SELFTEST done");
        }
    }
#endif

    void frame(bool toast_visible)
    {
        g_toast = toast_visible;
        run_pending_check();
        track_limits();

#ifdef SB_DEVLOG_SELFTEST
        static bool done = false;

        if(! done && ! g_in_selftest)
        {
            done = true;
            g_in_selftest = true;
            selftest();
            g_in_selftest = false;
        }
#endif
    }

    bool check_progress()
    {
        int earned_bits = extra_score(EARNED_SLOT);
        int state_bits = extra_score(STATE_SLOT);
        line text;

        if(earned_bits < 0 || (earned_bits >> (GAME_COUNT * 2)) != 0)
        {
            text.append(" earned_record ");
            text.append(bn::to_string<12>(earned_bits));
        }

        if(state_bits < 0 || (state_bits >> STATE_USED_BITS) != 0)
        {
            text.append(" state_record ");
            text.append(bn::to_string<12>(state_bits));
        }

        int king_bits = extra_score(KING_SLOT);

        if(king_bits < 0 || (king_bits >> KING_USED_BITS) != 0 ||
           (progress::king_trophy_hung() && (progress::king_caught_count() == 0 ||
                                             progress::king_trophy_catcher() >= character_count)))
        {
            text.append(" king_record ");
            text.append(bn::to_string<12>(king_bits));
        }

        bool all_handed_over = true;

        for(int game = 0; game < GAME_COUNT; ++game)
        {
            int earned = progress::earned_tier(game);
            int awarded = progress::awarded_tier(game);

            if(earned < progress::TIER_NONE || earned > progress::TIER_GOLD || awarded < progress::TIER_NONE ||
               awarded > earned)
            {
                text.append(" game ");
                text.append(bn::to_string<4>(game));
                text.append(" earned ");
                text.append(bn::to_string<4>(earned));
                text.append(" awarded ");
                text.append(bn::to_string<4>(awarded));
            }

            all_handed_over = all_handed_over && awarded == progress::TIER_GOLD;
        }

        if(progress::ending_seen() && ! all_handed_over)
        {
            text.append(" ending_seen_without_all_gold_handed_over");
        }

        // Ma Long (decision 0040, slot 35): beaten bit 0, announced bit 1, wins bits 2-9, Bo has cheered bit 10; beaten exactly when he
        // has been beaten at least once.
        int malong_bits = extra_score(record_slot::PINGPONG_MALONG);

        if(malong_bits < 0 || (malong_bits >> 11) != 0 || progress::malong_beaten() != (progress::malong_wins() > 0))
        {
            text.append(" malong_record ");
            text.append(bn::to_string<12>(malong_bits));
        }

        // The skis (decision 0065, slot 39): bit 0 unlocked, bit 1 Cherry's walk-up; nothing above.
        int skis_bits = extra_score(record_slot::SKIS);

        if(skis_bits < 0 || (skis_bits >> 2) != 0)
        {
            text.append(" skis_record ");
            text.append(bn::to_string<12>(skis_bits));
        }

        // The jingle bells (decision 0113, slot 46): bit 0 unlocked, bit 1 Ella's walk-up; nothing above.
        int bells_bits = extra_score(record_slot::JINGLE_BELLS);

        if(bells_bits < 0 || (bells_bits >> 2) != 0)
        {
            text.append(" bells_record ");
            text.append(bn::to_string<12>(bells_bits));
        }

        if(text.empty())
        {
            g_bad_earned = -1;
            g_bad_state = -1;
            g_bad_king = -1;
            g_bad_malong = -1;
            g_bad_skis = -1;
            g_bad_bells = -1;
            return true;
        }

        if(earned_bits != g_bad_earned || state_bits != g_bad_state || king_bits != g_bad_king ||
           malong_bits != g_bad_malong || skis_bits != g_bad_skis || bells_bits != g_bad_bells)
        {
            g_bad_bells = bells_bits;
            g_bad_skis = skis_bits;
            g_bad_malong = malong_bits;
            g_bad_king = king_bits;
            g_bad_earned = earned_bits;
            g_bad_state = state_bits;
            BN_LOG("CHECK FAIL progress", text);
        }

        return false;
    }

    bool check_level_open(int game, int level)
    {
        if(progress::level_unlocked(game, level))
        {
            return true;
        }

        BN_LOG("CHECK FAIL locked ", game, " ", level);
        return false;
    }
}

#endif
