// Snow Dash's forest banks (decision 0069): both sides of the hill, put together while you ride from the pieces in
// sled_hill.bmp (tools/art/make_sled.py, bank_pieces()). The trees are part of the background, not sprites: a piece is
// copied into the hill's map just below the bottom of the screen (hill_map), so a path through the trees is a real gap.
//
// A piece is 40 x 64 background pixels (5 x 8 map cells) = 80 px of hill (BANK_PIECE_LEN); a path is two pieces. Two
// pieces join where their ends are the same joint. The left bank's pieces start at multiples of 80, the right bank's 40
// further down, so the two sides don't line up.
#ifndef SLED_BANK_H
#define SLED_BANK_H

#include "bn_assert.h"
#include "bn_common.h"
#include "bn_fixed.h"
#include "bn_memory.h"
#include "bn_optional.h"
#include "bn_regular_bg_item.h"
#include "bn_regular_bg_map_cell.h"
#include "bn_regular_bg_map_item.h"
#include "bn_regular_bg_map_ptr.h"
#include "bn_regular_bg_ptr.h"
#include "bn_vector.h"

#include "bn_regular_bg_items_sled_hill.h"

namespace sled
{
    // A tiny random generator for laying out the hill and its banks (each run starts it from its own seed).
    struct course_random
    {
        unsigned state;

        int range(int lo, int hi)
        {
            state = state * 1103515245u + 12345u;
            return lo + int((state >> 16) % unsigned(hi - lo + 1));
        }
    };

    constexpr int BANK_PIECE_LEN = 80;          // a piece's length in px of hill (64 px on the screen)
    constexpr int BANK_AHEAD = 180;             // a piece is drawn once its top is this close below the sled (12 px below
                                                // the bottom of the screen; its rows are off the top then)
    constexpr int PATH_BLOCK_LEN = 2 * BANK_PIECE_LEN;
    constexpr int PATH_IN_START = 30;           // a way in: someone's middle is at the path's outer end this far into
                                                // the two pieces (make_sled.py: PATH_IN_Y / 0.8), and ...
    constexpr int PATH_OUT_START = 50;          // ... a way out starts at the side of the hill (PATH_OUT_Y / 0.8)

    enum bank_joint { JOINT_A, JOINT_B, JOINT_CLEAR, JOINT_OPEN };

    enum bank_piece_id      // in bank_pieces()' order
    {
        BP_AA_1, BP_AA_2, BP_AB_1, BP_AB_2, BP_BA_1, BP_BA_2, BP_BB_1, BP_BB_2,     // forest
        BP_A_CLEAR, BP_CLEAR_A, BP_CLEAR_1, BP_CLEAR_2, BP_CLEAR_3,                 // a clearing: in, out, through
        BP_A_OPEN, BP_OPEN,                                                         // the end of the bank, open snow
        BP_IN, BP_IN_2, BP_OUT, BP_OUT_2                                            // the paths (two pieces each)
    };

    // The hill's background map (in RAM: 2 KB, EWRAM): sled_hill's first map with the banks drawn into it.
    class hill_map
    {
    public:
        static bn::regular_bg_ptr create()
        {
            bn::memory::copy(*bn::regular_bg_items::sled_hill.map_item().cells_ptr(), 32 * 32, cells()[0]);
            bn::regular_bg_item item(bn::regular_bg_items::sled_hill.tiles_item(),
                                     bn::regular_bg_items::sled_hill.palette_item(),
                                     bn::regular_bg_map_item(cells()[0], bn::size(32, 32)));
            return item.create_bg(0, 0);
        }

        // Draws piece `id` with its top at hill distance d, on the left (side < 0) or mirrored on the right.
        static void draw(int id, int d, int side)
        {
            const bn::regular_bg_map_cell* from = bn::regular_bg_items::sled_hill.map_item().cells_ptr() + 32 * 32 +
                                                  (id / 6) * 8 * 32 + (id % 6) * 5;
            int row0 = d / 10;                  // (8 background px = 10 px of hill; d is always a multiple of 10)

            for(int r = 0; r < 8; ++r)
            {
                bn::regular_bg_map_cell* to = cells() + ((row0 + r) & 31) * 32;

                for(int c = 0; c < 5; ++c)
                {
                    if(side < 0)
                    {
                        to[1 + c] = from[r * 32 + c];
                    }
                    else
                    {
                        to[30 - c] = bn::regular_bg_map_cell(from[r * 32 + c] ^ 0x400);     // (mirrored)
                    }
                }
            }
        }

    private:
        static bn::regular_bg_map_cell* cells()
        {
            alignas(int) BN_DATA_EWRAM_BSS static bn::regular_bg_map_cell map_cells[32 * 32];
            return map_cells;
        }
    };

    // One side's forest: picks the pieces, in order down the hill.
    class bank
    {
    public:
        // From just above the top of the screen with the sled at `travel` (a multiple of 80), down to `end` (a level:
        // a multiple of 80 where the trees stop and the open snow starts; < 0: never).
        void reset(int side, unsigned seed, int travel, int end)
        {
            _side = side;
            _rnd = { seed };
            _next_d = travel - BANK_PIECE_LEN - (side > 0 ? BANK_PIECE_LEN / 2 : 0);
            _end_d = end < 0 ? -1 : end + (side > 0 ? BANK_PIECE_LEN / 2 : 0);
            _has_end = end >= 0;
            _joint = JOINT_A;
            _half = -1;
            _last = -1;
            _paths.clear();
            _clear_from = 0;
            _clear_to = -1;
        }

        // The first place from d on where a path can start (multiples of 80, or 40 off on the right).
        int earliest(int d) const
        {
            int first = _next_d + (_half >= 0 ? BANK_PIECE_LEN : _joint == JOINT_A ? 0 : BANK_PIECE_LEN);

            if(! _paths.empty())
            {
                first = bn::max(first, _paths.back().d + PATH_BLOCK_LEN);
            }

            while(first < d)
            {
                first += BANK_PIECE_LEN;
            }

            return first;
        }

        // A path at d (from earliest()): a way in or a way out.
        void add_path(int d, bool out)
        {
            BN_ASSERT(! _paths.full(), "Sled bank paths full");
            _paths.push_back({ d, out });
        }

        // A clearing between d0 and d1 (the end of a way in and the start of a way out).
        void add_clearing(int d0, int d1)
        {
            _clear_from = d0;
            _clear_to = d1;
        }

        // Draws the pieces that are about to come up the screen. Returns true if the map changed.
        bool update(int travel)
        {
            bool changed = false;

            while(_next_d - travel <= BANK_AHEAD)
            {
                _last = choose();
                hill_map::draw(_last, _next_d, _side);
                _next_d += BANK_PIECE_LEN;
                changed = true;
            }

            return changed;
        }

        // Endless: moves every distance back by `by` (a multiple of 320: the map's 256 px, so the rows stay put).
        void shift(int by)
        {
            _next_d -= by;
            _end_d -= by;
            _clear_from -= by;
            _clear_to -= by;

            for(path& p : _paths)
            {
                p.d -= by;
            }
        }

    private:
        struct path
        {
            int d;
            bool out;
        };

        int _side = -1;
        course_random _rnd = { 1 };
        int _next_d = 0;            // where the next piece goes
        int _end_d = -1;
        bool _has_end = false;
        int _joint = JOINT_A;       // the last piece's bottom joint
        int _half = -1;             // the second half of a path, if it's next
        int _last = -1;
        bn::vector<path, 4> _paths; // the paths to come, in order
        int _clear_from = 0, _clear_to = -1;

        // One of `count` pieces from `first`, not the last one again.
        int one_of(int first, int count)
        {
            int id = first + _rnd.range(0, count - 1);
            return id == _last ? first + (id - first + 1) % count : id;
        }

        int choose()
        {
            if(_half >= 0)
            {
                int id = _half;
                _half = -1;
                return id;                      // (its bottom is joint A)
            }

            if(_joint == JOINT_OPEN)
            {
                return BP_OPEN;
            }

            // How many pieces until a path or the end of the bank needs joint A.
            int room = 1000;

            if(! _paths.empty())
            {
                room = (_paths[0].d - _next_d) / BANK_PIECE_LEN;
            }
            else if(_has_end)
            {
                room = (_end_d - _next_d) / BANK_PIECE_LEN;
            }

            if(room <= 0)
            {
                BN_ASSERT(_joint == JOINT_A, "Sled bank joint ", _joint, " at ", _next_d);

                if(_paths.empty())
                {
                    _joint = JOINT_OPEN;
                    return BP_A_OPEN;
                }

                int id = _paths[0].out ? BP_OUT : BP_IN;
                _paths.erase(_paths.begin());
                _half = id + 1;
                return id;
            }

            bool clearing = _next_d >= _clear_from && _next_d < _clear_to;

            if(_joint == JOINT_CLEAR)
            {
                if(room >= 2 && (clearing || _rnd.range(0, 2) == 0))
                {
                    return one_of(BP_CLEAR_1, 3);
                }

                _joint = JOINT_A;
                return BP_CLEAR_A;
            }

            // Forest, with a little clearing now and then just for the look of it.
            if(_joint == JOINT_A && room >= 2 && (clearing || _rnd.range(0, 9) == 0))
            {
                _joint = JOINT_CLEAR;
                return BP_A_CLEAR;
            }

            bool to_b = room >= 2 && ! clearing && _rnd.range(0, 1);
            int first = _joint == JOINT_A ? (to_b ? BP_AB_1 : BP_AA_1) : (to_b ? BP_BB_1 : BP_BA_1);
            _joint = to_b ? JOINT_B : JOINT_A;
            return one_of(first, 2);
        }
    };
}

#endif
