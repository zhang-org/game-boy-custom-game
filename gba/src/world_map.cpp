// The walkable town map: the main menu of the game.
// Walk onto a place's red doormat to see its game and high score, press A to play.
// Extras: sit on a bench, pet the reindeer, dress the snowmen, find the 10 hidden presents (one for each of the family;
// each one found goes under the big tree), and press A facing nothing to throw a snowball (see "map extras" below).
// Who stands where: the NPC role table (sb_characters.h, decision 0075), see assign_people(). Billy fishes by his
// igloo at the pond and hands out the King of the Pond bait (talk_to_igloo, decision 0022).
#include "bn_affine_mat_attributes.h"
#include "bn_bg_palettes.h"
#include "bn_blending.h"
#include "bn_camera_ptr.h"
#include "bn_color.h"
#include "bn_keypad.h"
#include "bn_music.h"
#include "bn_optional.h"
#include "bn_sprites.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_span.h"
#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_vector.h"

#include "bn_music_items.h"
#include "bn_regular_bg_items_world_map.h"
#include "bn_regular_bg_items_world_top.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_world_door_glint.h"
#include "bn_sprite_items_world_fx.h"
#include "bn_sprite_items_world_trophy.h"
#include "bn_sprite_items_world_horse.h"
#include "bn_sprite_items_world_ornaments.h"
#include "bn_sprite_items_world_prints.h"
#include "bn_sprite_items_world_reindeer.h"
#include "bn_sprite_items_world_cats.h"
#include "bn_sprite_items_chr_lillian.h"
#include "bn_sprite_items_world_easton.h"
#include "bn_sprite_items_chr_cheng.h"
#include "bn_sprite_items_chr_cherry.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_core.h"
#include "sb_ending.h"
#include "sb_games.h"
#include "sb_ornament_screen.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_scores.h"
#include "sb_snow.h"
#include "sb_text.h"
#include "sb_ui.h"
#include "sb_world_layout.h"
#include "sb_devlog.h"

#ifdef SB_DEV
    #include "bn_core.h"
    #include "bn_sprite_items_world_markers.h"
    #include "sb_dev.h"

    // Butano's keypad replay (src/bn_keypad_manager.h, not a public header): bn::core::init() takes "keypad
    // commands" (two characters per frame) and the keypad reads them instead of the buttons until they run out.
    // The dev ROM's auto tour feeds its own buttons through it, a frame at a time (see "auto tour" below), so it
    // drives every screen (text boxes, menus, the games) without changing them.
    namespace bn::keypad_manager
    {
        void init(const string_view& commands);
    }
#endif

// SBT_MAP_SCENE_AUDIT: which scene the overlap check is in (nothing in any other build).
#ifdef SBT_MAP_SCENE_AUDIT
    #define AUDIT_SCENE(name) audit_scene = name;
#else
    #define AUDIT_SCENE(name)
#endif

namespace sb
{
    namespace
    {
        constexpr int CELL = 16;
        // How fast you walk, and run holding B, in tenths of a pixel per frame (a cell is 16 px). Decision 0085, Adam:
        // 1.0 (decision 0080) was too slow, and running 40% faster than its 2.0.
        constexpr int WALK_SPEED = 15;
        constexpr int RUN_SPEED = 28;
        constexpr int SCENE_SPEED = 2;    // pixels per frame when a scene walks people (or you) somewhere
        constexpr bn::fixed GLINT_VOLUME = 0.45, DOORMAT_VOLUME = 0.6;      // the quiet walk-up sounds (decision 0084)
        constexpr int SLIDE_SPEED = 3;    // pixels per frame while sliding on the ice
        constexpr int HALF_MAP = 256;     // the map image is 512x512, centred on (0, 0)

        enum direction
        {
            DIR_DOWN, DIR_UP, DIR_LEFT, DIR_RIGHT
        };

        // What people say when you talk to them, hit them with a snowball or sit on a bench (decision 0111; the words are
        // Adam's). A line belongs to a person, never to a spot (decision 0075). `to`: the players it's for, a bit each.
        // Whoever has lines for you says only those; everyone else gets the OTHERS lines. next_line() takes turns.
        // "[n]" is the player's name. Every row has to fit message()'s box with the longest name it can get.
        enum class say_when
        {
            ANY_TIME,
            BEFORE_MALONG,      // until Ma Long is beaten
            PLAIN_SNOWMAN,      // until Aiden's snowman wears something (decision 0112)
            WITH_BELLS,         // once the pony has her jingle bells (decision 0113)
        };

        struct spoken_line
        {
            int who;
            unsigned to;
            const char* line[2];
            int tip = 0;        // own_lines: the tip that goes with it (this person's 1st, 2nd ...), 0: the next one,
                                // NO_TIP: none (it's all in this box)
            say_when when = say_when::ANY_TIME;
        };

        constexpr int NO_TIP = -1, NO_TIP_HARD = -2;       // (NO_TIP_HARD: only said once Ping Pong's Hard is open)

        constexpr unsigned only(int character) { return 1u << character; }
        constexpr unsigned OTHERS = 0;
        constexpr unsigned ANYONE = ~0u;
        constexpr unsigned KIDS = only(chr::AIDEN) | only(chr::ELLA) | only(chr::ALYSSA);      // brother and sisters
        constexpr int NOBODY = -1;                                                              // (no one's line)

        // The first box of a talk. Adam, Charly and Billy (and Lillian, at the igloo when you're Billy) only have one for
        // their sibling: it comes before their usual talk. Cussing is always bleeped.
        constexpr spoken_line own_lines[] = {
            { chr::ADAM, only(chr::CHARLY), { "The f*** do you want.", "" } },
            { chr::ADAM, only(chr::CHARLY), { "Oh sh*t. It's you.", "" } },
            { chr::ADAM, only(chr::CHARLY), { "I don't give a f***, Charly.", "" } },
            { chr::CHARLY, only(chr::ADAM), { "Bruh. I'm in a f***ing game.", "" } },
            { chr::CHARLY, only(chr::ADAM), { "You made me die, dumba**.", "" } },
            { chr::CHARLY, only(chr::ADAM), { "F*** off with the camera.", "" } },
            { chr::BILLY, only(chr::LILLIAN), { "Shh! Lillian! The fish!", "" } },
            { chr::BILLY, only(chr::LILLIAN), { "No, you can't have my fish.", "" } },
            { chr::BILLY, only(chr::LILLIAN), { "Your cats ate my bait!", "" } },
            { chr::LILLIAN, only(chr::BILLY), { "Ew, Billy. Fish hands.", "" } },
            { chr::LILLIAN, only(chr::BILLY), { "Bruh, did you catch anything?", "" } },
            { chr::LILLIAN, only(chr::BILLY), { "Billy, the cats want fish.", "" } },
            { chr::LILLIAN, only(chr::BILLY), { "What do you want, Billy?", "" } },
            { chr::LILLIAN, only(chr::CHENG), { "Cheng, you're in MY way.", "" } },
            { chr::LILLIAN, only(chr::CHENG), { "Don't sneeze on my cats.", "" } },
            { chr::LILLIAN, only(chr::CHENG), { "Run along, Cheng.", "" } },
            { chr::LILLIAN, OTHERS, { "Go say hi to my cats, Pepper", "and Begonia. They love you!" } },
            { chr::LILLIAN, OTHERS, { "Begonia wants butt pats.", "Don't ask. Just do it." } },
            { chr::LILLIAN, OTHERS, { "If Pepper says she hasn't", "eaten, she's lying." } },
            { chr::CHENG, only(chr::LILLIAN), { "Out of my way, Lillian!", "" } },
            { chr::CHENG, only(chr::LILLIAN), { "Lillian! You're blocking me!", "" } },
            { chr::CHENG, only(chr::LILLIAN), { "Move it, Lillian!", "" } },
            { chr::CHENG, only(chr::LILLIAN), { "Ugh, you again? Move!", "" } },
            { chr::CHENG, only(chr::BO), { "What now, Bo?", "" } },
            { chr::CHENG, only(chr::BO), { "Mom said share the paddle!", "" } },
            { chr::CHENG, only(chr::BO), { "Not now, little bro!", "" } },
            { chr::CHENG, OTHERS, { "Huff... puff...", "" } },
            { chr::CHENG, OTHERS, { "Phew! Need... water...", "" } },
            { chr::CHENG, OTHERS, { "Can't stop! Okay, quick stop.", "" } },
            { chr::CHENG, OTHERS, { "My legs are on fire!", "" } },
            // (Bo's lines are one box each, Adam's choice; Cheng gets a line of his own, then a tip. Once Ma Long is beaten he has bo_after_malong instead.)
            { chr::BO, only(chr::CHENG), { "Cheng, you stink. Shower!", "" }, 3 },
            { chr::BO, only(chr::CHENG), { "Still running? From what?", "" }, 1 },
            { chr::BO, only(chr::CHENG), { "I'd still beat you, Cheng.", "" }, 2, say_when::BEFORE_MALONG },
            { chr::BO, OTHERS, { "Up for some ping pong?", "The table's in the Rec Hall." }, NO_TIP },
            { chr::BO, OTHERS, { "Think you're good at ping pong?", "Prove it in the Rec Hall." }, NO_TIP },
            { chr::BO, OTHERS, { "I'm just warming up. Go play", "a match in the Rec Hall!" }, NO_TIP },
            { chr::BO, OTHERS, { "Want a real challenge? Try", "Hard in the Rec Hall." }, NO_TIP_HARD },
            { chr::AIDEN, KIDS, { "Don't break it, [n]!", "" } },
            { chr::AIDEN, KIDS, { "What, [n]? I'm busy!", "" } },
            { chr::AIDEN, KIDS, { "No ponies on my snowman!", "" } },
            { chr::AIDEN, KIDS, { "Easton likes me best.", "" } },
            { chr::AIDEN, OTHERS, { "Help me dress up my snowman!", "" }, 1 },
            { chr::AIDEN, OTHERS, { "He'll be the best snowman in", "the park! Pick his outfit!" } },
            { chr::AIDEN, OTHERS, { "Emergency! My snowman", "needs a makeover!" }, 0, say_when::PLAIN_SNOWMAN },
            { chr::ELLA, KIDS, { "It's still my turn, [n].", "" } },
            { chr::ELLA, KIDS, { "Wash your hands first!", "" } },
            { chr::ELLA, KIDS, { "Shh, she's relaxing.", "" } },
            { chr::ELLA, KIDS, { "Did you feed Easton, [n]?", "" } },
            { chr::ELLA, OTHERS, { "She loves being brushed!", "" } },
            { chr::ELLA, OTHERS, { "She'll do anything for a", "carrot. Same, honestly." } },
            { chr::ELLA, OTHERS, { "I tell her all my secrets.", "She never tells anyone." } },
            { chr::ELLA, OTHERS, { "She jingles in her sleep now.", "" }, 0, say_when::WITH_BELLS },
            { chr::ELLA, OTHERS, { "Everyone hears us coming now!", "" }, 0, say_when::WITH_BELLS },
            { chr::ELLA, OTHERS, { "I polish every single bell.", "All twelve of them." }, 0, say_when::WITH_BELLS },
            { chr::ALYSSA, KIDS, { "No, you can't have a turn!", "" } },
            { chr::ALYSSA, KIDS, { "I'm faster than you, [n]!", "" } },
            { chr::ALYSSA, KIDS, { "Mom said it's MY turn!", "" } },
            { chr::ALYSSA, OTHERS, { "I never fall off! ...Today.", "" } },
            { chr::ALYSSA, OTHERS, { "Look, no hands! ...Whoa!", "" } },
            { chr::ALYSSA, OTHERS, { "She only listens to me.", "" } },
            { chr::CHERRY, OTHERS, { "Knitting goes faster with", "music!" } },
            { chr::CHERRY, OTHERS, { "I love this song! Don't you?", "" } },
            { chr::CHERRY, OTHERS, { "Too loud? Too quiet?", "" } },
        };

        // The second box: their tip.
        constexpr spoken_line tip_lines[] = {
            { chr::CHERRY, OTHERS, { "SELECT turns music on/off.", "" } },
            { chr::CHERRY, OTHERS, { "Sick of the music?", "SELECT shuts it up." } },
            { chr::CHERRY, OTHERS, { "SELECT turns music on/off.", "Talk to me to swap your hat!" } },
            { chr::CHERRY, OTHERS, { "Press SELECT to turn the", "music on or off." } },
            { chr::CHENG, OTHERS, { "Hold B to run with me.", "START: play as someone else." } },
            { chr::CHENG, OTHERS, { "Hold B to run. Keep up!", "START: play as someone else." } },
            { chr::CHENG, OTHERS, { "Hold B to run. Tired of being", "you? START: switch character." } },
            { chr::ALYSSA, OTHERS, { "Ride in the Winter Derby! Tap", "A, or hold A for tall fences!" } },
            { chr::ALYSSA, OTHERS, { "Winter Derby: tap A to jump,", "hold A for the tall fences." } },
            { chr::ALYSSA, OTHERS, { "Tall fence in the Winter", "Derby? Hold A longer!" } },
            { chr::LILLIAN, OTHERS, { "Press A next to a cat", "to pet it." } },
            { chr::LILLIAN, OTHERS, { "Press A to pet the cats.", "Not Easton's belly, though." } },
            { chr::AIDEN, OTHERS, { "Pick a hat, a scarf", "and a nose." } },
            { chr::AIDEN, OTHERS, { "Come back any time to", "change his outfit." } },
            { chr::AIDEN, OTHERS, { "Press A on the other snowmen", "to dress them up too." } },
            { chr::ELLA, OTHERS, { "Press A next to the pony", "to pet her." } },
            { chr::ELLA, OTHERS, { "Want to ride? Try the", "Winter Derby!" } },
            { chr::BO, OTHERS, { "The table's in the Rec Hall.", "" } },
            { chr::BO, OTHERS, { "Prove it in the Rec Hall.", "" } },
            { chr::BO, OTHERS, { "Go play a match in", "the Rec Hall!" } },
        };

        // Bo once Ma Long is beaten, all in one box: the paddle, then one of these. Until you've given him the paddle
        // (malong_cheered()) there's no paddle row and no rematch.
        constexpr const char* bo_paddle_rows[2] = { "Bo: The golden paddle's safe!", "Bo: I sleep with the paddle now." };
        constexpr const char* bo_after_malong[3][2] = {
            { "I still can't believe you", "beat Ma Long!" },
            { "Ma Long wants a rematch.", "Think you can do it again?" },
            { "So... can you teach me", "how you beat him?" },
        };

        // Cherry's SELECT tip and Cheng's START tip are always said: when you play as one of them, a neighbour says it
        // last, in their own words.
        struct neighbour_tip { int you; int who; const char* line[2]; };
        constexpr neighbour_tip neighbour_tips[] = {
            { chr::CHERRY, chr::ELLA, { "The pony likes music too!", "SELECT turns it on and off." } },
            { chr::CHENG, chr::BO, { "Tired of running? Press START", "to play as someone else!" } },
        };

        // Adam and Charly stand on either side of the Christmas tree (world_guide_spots): they explain the
        // ornaments (the intro), hand them over and give hints. If the player is one of them, the other one
        // does everything alone (the lines say "we", so they work for one guide or two). Their roles have no
        // stand-in (npc_role::GUIDE_ADAM / GUIDE_CHARLY, decision 0075).
        constexpr const char* guide_names[2] = { "Adam", "Charly" };
        constexpr int guide_roles[2] = { npc_role::GUIDE_ADAM, npc_role::GUIDE_CHARLY };

        // The intro, the first time a save comes to the map (it plays once: there's no "Explain again" any more).
        // guide 0 = Adam, 1 = Charly. The first line gets the player's name in front ("Hi Ella!"). Lines from the
        // personalization doc (stage 4): the score lines and "Medium opens after Bronze" are gone.
        struct guide_line { int guide; const char* line1; const char* line2; };
        constexpr guide_line intro_lines[] = {
            { 0, "Welcome to", "Christmas Park!" },     // "Hi Ella! Welcome to"
            { 1, "Our tree is a bit barren.", "Please help us decorate it!" },
            { 0, "Every game in the park wins", "you an ornament. 7 in total!" },
            { 1, "Beat Easy for Bronze, Medium", "for Silver and Hard for Gold." },
            { 0, "Oh, and we lost 10 presents!", "They're all around the park." },
            { 1, "Get all 7 Golds and find all", "10 presents to finish our tree!" },
            { 0, "Click A on the tree to check", "your progress!" },
            { 1, "It's a big park, so hold B", "to run. Have fun!" },
        };

        constexpr int max_npcs = world_npc_spot_count + 2;

        // The 10 hidden presents (stage 4, decision 0026): one for each of the family (present i is for character i,
        // sb::chr), each its own wrapping and size. world_fx frames (make_world_sprites.py): present i is
        // PRESENT_FRAME + i, glinting PRESENT_GLINT_FRAME + i. Found, it sits under the big tree at
        // world_tree_present_slots[i], in the pile's smaller frame PILE_FRAME + i (living town, decision 0039).
        constexpr int PRESENT_FRAME = 16;
        constexpr int PRESENT_GLINT_FRAME = PRESENT_FRAME + world_present_count;
        constexpr int KING_BAIT_FRAME = PRESENT_GLINT_FRAME + world_present_count;     // Billy's King of the Pond bait
        constexpr int PILE_FRAME = KING_BAIT_FRAME + 1;
        constexpr int SKIS_FRAME = 64;                  // the skis Cherry gives you (decision 0065)
        constexpr int BELLS_FRAME = 71;                 // the pony's harness with jingle bells from Ella (decision 0113)
        constexpr int PONY_HARNESS_FRAMES = 5;          // world_horse: the same 5 frames again, with the harness on

        // --- the living town (decision 0039): people and animals who move about on their own.
        constexpr int CHERRY_KNIT_FRAME = FRAME_COUNT;  // chr_cherry 12-15: knitting (make_characters.py KNIT_KINDS)
        constexpr int CHENG_RUN_FRAME = FRAME_COUNT;    // chr_cheng 12-17: jogging down, up, side, 2 strides each
        constexpr int AIDEN_BUILD_FRAME = FRAME_COUNT;  // chr_aiden 12-13: kneeling, patting his snowman (decision 0051)
        constexpr int ELLA_GROOM_FRAME = FRAME_COUNT;   // chr_ella 12-13: facing right, the brush arm out (decision 0051)
        // Decision 0074 (make_characters.py PHOTO_KINDS, GAME_KINDS, CAT_KINDS):
        constexpr int ADAM_PHOTO_FRAME = FRAME_COUNT;   // chr_adam 12-17: camera at his chest, aim, flash (facing you),
                                                        // aim, flash (facing right), looking at the photo
        constexpr int CHARLY_GAME_FRAME = FRAME_COUNT;  // chr_charly 12-15: playing on his handheld (2), a win, a wince
        constexpr int LILLIAN_CAT_FRAME = FRAME_COUNT;  // chr_lillian 12-14: crouching, petting a cat (2), a treat
        constexpr int JOG_SPEED = 1;                    // pixels per frame: as fast as you walk (running is 2),
                                                        // decision 0045 (it was 3, which Adam found far too fast)
        constexpr int JOG_STRIDE_FRAMES = 8;            // frames per jogging stride picture (2 strides a cell)
        constexpr int JOG_PATIENCE = 40;                // frames Cheng waits for you to get out of his way, then turns
        constexpr int JOG_LOOK = 7;                     // cells ahead of him the cats keep clear (112 frames)
        constexpr int CAT_PATIENCE = 240;               // frames he (or the pony) waits for a boxed-in cat, then turns
        constexpr int CAT_FRAMES = 6;                   // world_cats: per cat, these poses (make_world_sprites.py)
        constexpr int CAT_SIT = 0, CAT_WALK = 1, CAT_GROOM = 3, CAT_SLEEP = 4, CAT_PURR = 5;
        constexpr int CAT_STRIDE = 6;                   // pixels walked per walking picture (0079: it was 4)
        constexpr int BUTT_UP = 20;                     // the pose: Begonia sticks her butt up for a pat (decision 0079);
                                                        // + 0, 1 wiggling, + 2 a hand on it
        constexpr int PAT_NEAR = 1;                     // Begonia's butt is this much nearer for a pat (pixels)

        // Standing, facing right, patting Begonia: everyone's last 2 frames, the hand up and down (decision 0087).
        int pat_frame(const bn::sprite_item& item, bool down)
        {
            return item.tiles_item().graphics_count() - 2 + down;
        }

        constexpr int BEGONIA = 1;
        constexpr int LILLIANS_CATS = 2;
        constexpr int CAT_COUNT = LILLIANS_CATS + 1;    // ... and Easton (decision 0073)
        constexpr const char* cat_names[CAT_COUNT] = { "Pepper", "Begonia", "Easton" };
        // What a cat does when you talk to it (they rotate; [cat][turn]).
        constexpr const char* cat_lines[LILLIANS_CATS][3][2] = {
            { { "Pepper purrs.", "Prrrrrr..." }, { "Pepper rolls over for a", "belly rub!" },
              { "Pepper: Mrrp?", "(She wants a snack.)" } },
            { { "You patted Begonia on the", "butt. She loved it!" }, { "Pat pat pat! Begonia sticks", "her butt up for more." },
              { "Begonia: Mew!", "(More butt pats, please.)" } },
        };

        // ... and at the fishing hole, when you're Billy (decision 0075).
        constexpr const char* cat_fishing_lines[LILLIANS_CATS][3][2] = {
            { { "Pepper is watching the hole.", "She's sure there's a fish." }, { "Pepper purrs, then turns", "right back to the hole." },
              { "Pepper: Mrrp?", "(Is it fish time yet?)" } },
            { { "You patted Begonia on the", "butt. Now she wants a fish." }, { "Begonia dips a paw in. Brrr!", "No fish. She'll keep waiting." },
              { "Begonia: Mew!", "(Fish first. Then butt pats.)" } },
        };
        constexpr world_cell cat_fishing_spots[LILLIANS_CATS] = { { 8, 22 }, { 9, 22 } };   // right of the hole, below the
                                                                                        // doormat's scenes
        // When you're Lillian: Pepper's treats.
        constexpr const char* pepper_treat_lines[3][2] = {
            { "Crunch crunch! Pepper ate it", "all. She wants another one." },
            { "Pepper takes the treat and", "purrs while she chews." },
            { "Pepper licks your hand clean.", "Not one crumb left!" },
        };
        // When you're Ella: brushing the pony.
        constexpr const char* brush_lines[3][2] = {
            { "Brush, brush, brush...", "Look how shiny she is!" },
            { "The pony leans into the", "brush. Right there!" },
            { "Swish, swish! The pony", "closes her eyes. So happy!" },
        };

        constexpr int CAT_HOLE_FRAME = LILLIANS_CATS * CAT_FRAMES;          // Pepper, Begonia: staring at the fishing hole
        constexpr int BUTT_UP_FRAME = CAT_HOLE_FRAME + LILLIANS_CATS;       // Begonia: BUTT_UP + 0, 1, 2

        // Easton (decision 0073): Adam's old cat, now Ella, Aiden and Alyssa's. He's a bit bigger than the other two, so he
        // has his own 32x32 sheet, world_easton (decision 0079), placed like their 16x16 ones. Its frames: 0-2, 4 and 5
        // like the other two, 3 stares at nothing instead of grooming, and these.
        constexpr int EASTON_STARE = CAT_GROOM, EASTON_FLOP = 6, EASTON_NIBBLE = 8, EASTON_SNIFF = 10, EASTON_BUTT = 11,
                      EASTON_HISS = 12, EASTON_BITE = 13;
        constexpr int EASTON_HALF_WIDTH = 11;           // of what's drawn (the other two: 8)
        constexpr int EASTON_GREET_CELLS = 6;           // he runs to Adam or Charly from this close (cells) ...
        constexpr int EASTON_GREET_WALK = 10;           // ... if it's at most this many steps
        constexpr int FISH_FRAME = 65;                  // world_fx: Billy's fish for him, and (+ 1) half eaten

        // What he does when you talk to him (they rotate).
        constexpr const char* easton_family_lines[3][2] = {
            { "Bonk! Easton headbutts you.", "He has a very hard head." },
            { "Easton wants pets.", "All of the pets. Right now." },
            { "Easton leans on your leg.", "Purrrrrr..." },
        };
        constexpr const char* easton_friend_lines[3][2] = {
            { "Bonk! Easton headbutts you.", "That means he likes you!" },
            { "Easton sniffs your hand,", "then bonks it. Approved!" },
            { "Bonk! ...Bonk! You're one", "of Easton's people now." },
        };
        constexpr const char* easton_old_friend_lines[3][2] = {
            { "BONK! He remembers you!", "He won't stop purring." },
            { "Easton sits on your shoes.", "He missed you so much!" },
            { "BONK! BONK! BONK!", "Best friends since forever." },
        };
        // Billy (decision 0079). Easton doesn't like him until he gets a fish, and not any more once Billy says No.
        constexpr const char* easton_billy_lines[3][2] = {              // never had a fish
            { "What did I ever do to you?", "I haven't even said hi yet!" },
            { "Ow, my feelings! Everybody", "likes me! Ask the fish!" },
            { "I said hi. He said HSSS.", "I don't think that's a hi." },
        };
        constexpr const char* easton_billy_no_lines[3][2] = {
            { "Easton glares at you from a", "safe distance." },
            { "Easton turns up his nose.", "No fish, no friends." },
            { "Easton: Hss.", "(Come back with a fish.)" },
        };
        constexpr const char* easton_ex_lines[3][2] = {                 // he had one, then Billy said No
            { "One fish ago, we were", "friends! Best friends!" },
            { "You bonked me! With love!", "Did that mean nothing?" },
            { "I said no ONE time! Who", "remembers that? ...Cats do." },
        };
        constexpr const char* easton_ex_no_lines[3][2] = {
            { "Easton adds it to his list.", "It's a long list." },
            { "Easton has nothing more to", "say to you. Except hsss." },
            { "Two noes. Easton can count,", "you know." },
        };
        constexpr const char* easton_won_back_lines[3][2] = {
            { "Bonk! You're forgiven.", "Friends again! For now." },
            { "Sniff... chomp... BONK!", "What fight? There's no fight." },
            { "Easton takes you back.", "The fish did the talking." },
        };
        constexpr const char* easton_more_fish_lines[3][2] = {          // friends
            { "Bonk! Easton smells fish.", "Got another one?" },
            { "Easton bonks your pocket.", "The fish pocket." },
            { "Bonk! Easton sits down and", "waits. For fish." },
        };
        constexpr const char* easton_ate_lines[3][2] = {
            { "CHOMP! Easton loves you,", "Billy. (And your fish.)" },
            { "Gone in two bites. Bonk!", "Still best friends." },
            { "Easton licks his whiskers.", "Best fisherman in the park!" },
        };
        constexpr const char* easton_offended_lines[3][2] = {           // friends, until he heard No
            { "No?! Easton can't believe it.", "The friendship is over." },
            { "Easton takes back his bonk.", "He takes back ALL the bonks." },
            { "Easton's tail goes FWOOF.", "You're not friends anymore." },
        };
        constexpr const char* easton_offended_billy_lines[3][2] = {
            { "Wait! I meant later!", "Easton? Buddy?" },
            { "But... we had something", "special! We had fish!" },
            { "I have to keep SOME fish!", "I'm a fisherman!" },
        };
        // Press A on him while he's on his back (decision 0079): he bites, whoever you are.
        constexpr const char* easton_bite_lines[3][2] = {
            { "CHOMP! Never touch the", "belly. It was a trap!" },
            { "CHOMP! It looked so soft.", "That's how he gets you." },
            { "CHOMP! Everybody falls for", "the belly. Every time." },
        };
        constexpr const char* easton_bite_billy_lines[2] = { "Billy: I trusted that belly!", "" };
        constexpr const char* easton_bite_cheng_lines[2] = { "Cheng: Ow! Ow! Ah... ACHOO!", "Bitten AND allergic." };
        // What Aiden says about him once his snowman is dressed (they rotate with his sledding line).
        constexpr const char* aiden_snowman_lines[3][2] = {
            { "My cat Easton watched us! He", "says it needs whiskers." },
            { "Looking sharp! Now let's go", "sledding on Cascade Mountain!" },
            { "Easton's home, eating his", "grass. He thinks he's a cow!" },
        };
        static_assert(world_present_count == progress::PRESENT_COUNT, "make_world.py and sb_progress.h disagree");

        // --- map extras: benches, snowmen, snowballs (world_map_scene(), "map extras")

        // One of these shows in a plain box (no speaker) when you sit down on a bench (round 9, decision 0057: it
        // used to be the nearest person talking).
        constexpr spoken_line bench_lines[] = {
            { NOBODY, OTHERS, { "A comfy bench. You sit and", "watch the snow fall." } },
            { NOBODY, OTHERS, { "Time for a little break.", "Christmas is busy!" } },
            { NOBODY, OTHERS, { "Your butt is freezing.", "Worth it." } },
            { NOBODY, OTHERS, { "Shh... you can almost hear", "the snowflakes landing." } },
            { NOBODY, OTHERS, { "The bench is cold, but the", "view is lovely." } },
            { NOBODY, OTHERS, { "This would be perfect with", "some hot chocolate." } },
        };

        // What each person says when your snowball hits them. Lines for one thrower join the ones for ANYONE (Ella and
        // Alyssa only say the KIDS ones to their siblings).
        constexpr const char* NICE_THROW = "Ok, nice throw.";      // (never before "Take a photo of THAT.": decision 0112)

        constexpr spoken_line snowball_lines[] = {
            { chr::ADAM, only(chr::CHARLY), { "Charly. Stop.", "" } },
            { chr::ADAM, ANYONE, { "Stop doing that.", "" } },
            { chr::ADAM, only(chr::CHARLY), { "F*** you bruhv.", "" } },
            { chr::ADAM, ANYONE, { "Chill bruh.", "" } },
            { chr::ADAM, ANYONE, { "...", "" } },
            { chr::CHARLY, only(chr::ADAM), { "Bruh, let me play my game bro.", "" } },
            { chr::CHARLY, ANYONE, { "Hey! Not in the glasses!", "" } },
            { chr::CHARLY, ANYONE, { NICE_THROW, "" } },
            { chr::CHARLY, ANYONE, { "Bruh, c'mon dawg.", "" } },
            { chr::BILLY, only(chr::LILLIAN), { "Lillian! You're scaring", "the fish!" } },
            { chr::BILLY, ANYONE, { "Hey, I'm fishing here.", "" } },
            { chr::BILLY, only(chr::LILLIAN), { "That's it! No fish", "for your cats!" } },
            { chr::BILLY, ANYONE, { "Splat! Right on my hat!", "Good one!" } },
            { chr::BILLY, only(chr::LILLIAN), { "Next time, you're the", "bait." } },
            { chr::BILLY, ANYONE, { "...", "" } },
            { chr::BO, only(chr::CHENG), { "Cheng! You made me lose", "count of my bounces!" } },
            { chr::BO, ANYONE, { "Really? Mid-bounce?", "" } },
            { chr::BO, only(chr::CHENG), { "Shouldn't you be", "running, Cheng?" } },
            { chr::BO, ANYONE, { "I would've returned that", "with a paddle." } },
            { chr::BO, ANYONE & ~only(chr::CHENG), { "Did Cheng put you", "up to this?" } },
            { chr::CHERRY, ANYONE, { "That's it! No more", "Santa hats for you!" } },
            { chr::CHERRY, ANYONE, { "You made me drop", "a stitch!" } },
            { chr::CHERRY, ANYONE, { "I have needles, you know.", "" } },
            { chr::LILLIAN, only(chr::CHENG), { "Bruh. Go run somewhere else.", "" } },
            { chr::LILLIAN, only(chr::BILLY), { "Billy, you smell like fish.", "" } },
            { chr::LILLIAN, ANYONE, { "Bruh, stop.", "" } },
            { chr::LILLIAN, only(chr::CHENG), { "Cheng, I will trip you.", "" } },
            { chr::LILLIAN, only(chr::BILLY), { "Bruh. Go fish.", "" } },
            { chr::LILLIAN, ANYONE, { "Hey, stop that.", "" } },
            { chr::LILLIAN, only(chr::CHENG), { "Keep jogging, Cheng.", "" } },
            { chr::LILLIAN, only(chr::BILLY), { "The cats saw that, Billy.", "They won't forget." } },
            { chr::LILLIAN, ANYONE, { "...", "" } },
            { chr::CHENG, only(chr::LILLIAN), { "Lillian! I'm RUNNING here!", "" } },
            { chr::CHENG, only(chr::BO), { "Is that all you've got,", "little bro?" } },
            { chr::CHENG, ANYONE & ~only(chr::BO), { "Hey! Hit Bo next!", "" } },
            { chr::CHENG, only(chr::BO), { "Hey, Bo! Save that arm", "for ping pong!" } },
            { chr::CHENG, only(chr::LILLIAN), { "Don't you have cats", "to bother?" } },
            { chr::CHENG, ANYONE, { "Ha! Pretty good arm! Try", "the Snow Fort sometime!" } },
            { chr::CHENG, only(chr::LILLIAN), { "Lucky shot. You could", "never catch me!" } },
            { chr::CHENG, only(chr::BO), { "Bo! Put the ball down and", "come catch me!" } },
            { chr::CHENG, ANYONE, { "...", "" } },
            { chr::CHENG, only(chr::BO), { "I'm telling Mom, Bo.", "" } },
            { chr::ELLA, KIDS, { "Hey, stop that, [n]!", "" } },
            { chr::ELLA, KIDS, { "[n]! You'll scare", "the pony!" } },
            { chr::ELLA, KIDS, { "Careful, [n]. The pony's", "on my side." } },
            { chr::ELLA, ~KIDS, { "Hey! I was busy thinking", "about ponies!" } },
            { chr::ELLA, ~KIDS, { "Eek! Snowball! Ha ha,", "do it again!" } },
            { chr::ELLA, ~KIDS, { "...", "" } },
            { chr::AIDEN, KIDS, { "[n]! Watch out for", "my snowman!" } },
            { chr::AIDEN, ANYONE, { "Bonk! Right on target!", "Not bad!" } },
            { chr::AIDEN, KIDS, { "No fair! It's always", "two against one!" } },
            { chr::AIDEN, ANYONE, { "Hey! A sneak attack?!", "I'll get you back!" } },
            { chr::AIDEN, KIDS, { "My snowman's going to", "get you, [n]!" } },
            { chr::AIDEN, ANYONE, { "...", "" } },
            { chr::ALYSSA, KIDS, { "Hey, stop that, [n].", "I'm telling mom!" } },
            { chr::ALYSSA, KIDS, { "[n]! I'm trying to", "ride here!" } },
            { chr::ALYSSA, KIDS, { "MOOOM! [n] hit me!", "" } },
            { chr::ALYSSA, KIDS, { "No more pony rides", "for you, [n]!" } },
            { chr::ALYSSA, ~KIDS, { "Whoa! Even a pony would", "have dodged that! Ha!" } },
            { chr::ALYSSA, ~KIDS, { "Hey! Snow in my boots!", "Brrr!" } },
            { chr::ALYSSA, ~KIDS, { "...", "" } },
        };

        // What you say when they throw one back and it hits you ("[n]": whoever threw it).
        constexpr spoken_line hit_back_lines[] = {
            { NOBODY, OTHERS, { "Hey, [n]!", "" } },
            { NOBODY, OTHERS, { "Hey! No fair, [n]!", "" } },
            { NOBODY, OTHERS, { "Hey! Okay, we're even, [n]!", "" } },
        };

        // Who each hidden present is for: present i is for character i (sb::chr order: Adam, Charly, Billy, ...), so
        // with progress::PRESENT_COUNT = 10 there's one for everyone. "A present for Bo!" when you find it.
        int present_owner(int present)
        {
            return present % character_count;
        }

        // A present count in capitals, for "ALL TEN?!" (follows progress::PRESENT_COUNT).
        const char* count_in_capitals(int count)
        {
            constexpr const char* words[] = { "ZERO", "ONE", "TWO", "THREE", "FOUR", "FIVE", "SIX", "SEVEN", "EIGHT",
                                              "NINE", "TEN", "ELEVEN", "TWELVE" };
            return count >= 0 && count < int(sizeof(words) / sizeof(words[0])) ? words[count] : "OF THEM";
        }

        // A snowman's outfit (world_fx frame 6 + outfit) and what you see the first time you give it one.
        constexpr const char* outfit_lines[progress::SNOWMAN_OUTFITS][2] = {
            { "You take the earmuffs off.", "It likes being plain too!" },
            { "You give the snowman a", "top hat. Dapper!" },
            { "You swap the hat for a cozy", "red scarf. Toasty!" },
            { "You swap the scarf for fluffy", "earmuffs. Snug as a bug!" },
        };
        // Where each outfit goes, from the snowman's cell: the head (12 px wide) is drawn on the top layer from
        // 10 to 3 px above the top of its cell (tools/art/make_world.py paint_snowman()). Sprite centre offsets
        // in pixels: the hat's brim sits on the top of the head, the scarf on the neck, and the earmuffs' puffs
        // hug the sides of the head with the band just over it.
        constexpr int outfit_dx[progress::SNOWMAN_OUTFITS] = { 0, 0, 0, 0 };
        constexpr int outfit_dy[progress::SNOWMAN_OUTFITS] = { 0, -16, 3, -10 };

        // The Reindeer Roost's yard (blocked cells: the hay shelter, the sleigh and the two reindeer; round 8,
        // decision 0047: no cabin any more). The hay shelter's cells are part of it.
        bool reindeer_yard_cell(int x, int y)
        {
            return x >= world_reindeer_yard.x0 && x <= world_reindeer_yard.x1 &&
                   y >= world_reindeer_yard.y0 && y <= world_reindeer_yard.y1;
        }

        bool hay_cell(int x, int y)
        {
            for(const world_cell& c : world_hay_cells)
            {
                if(c.x == x && c.y == y)
                {
                    return true;
                }
            }

            return false;
        }

        // The family house whose front door (or the wall right beside it) is cell (x, y), or nullptr (decision 0047).
        const char* family_door_at(int x, int y)
        {
            for(const world_family_door& d : world_family_doors)
            {
                if(d.y == y && x >= d.x - 1 && x <= d.x + 1 && world_layout[y][x] == 'B')
                {
                    return d.family;
                }
            }

            return nullptr;
        }

        // Draw order. The town picture has two layers: the ground, and a "top" layer with the trees, houses,
        // lamps and snowmen. Sprites normally sit between the two (so they are in front of the ground but
        // behind the top layer). A person standing lower on the screen than a tree is in front of it, so
        // they hop in front of the top layer (BG priority 2 -> they win the tie with the top layer).
        constexpr int PRIORITY_IN_FRONT = 2;
        constexpr int PRIORITY_BEHIND = 3;
        constexpr int TOP_LAYER_PRIORITY = 2;
        constexpr int GROUND_PRIORITY = 3;

        // The feet of the 16x32 sprites sit at the bottom of their cell, i.e. 16 px below the sprite's centre.
        constexpr int FEET_OFFSET = 16;

        // The draw order the depth audit worked out pixel by pixel (tools/art/depth_audit.py, sb_world_layout.h
        // world_depth) for a person whose sprite centre is (x, y): bit 0 = behind the top layer, bit 1 = nothing on
        // the top layer overlaps them there (either is fine). -1 when it doesn't know: not on a cell or straight
        // between two neighbouring ones by whole pixels (a scene's odd spot, sitting on a bench), or a place no one
        // walks.
        int depth_at(const bn::fixed& x, const bn::fixed& y)
        {
            constexpr int FRACTION = (1 << bn::fixed::precision()) - 1;

            if((x.data() & FRACTION) || (y.data() & FRACTION))
            {
                return -1;
            }

            int ox = x.integer() + HALF_MAP - CELL / 2;     // world_x(): the sprite's centre is 8 px into its cell
            int oy = y.integer() + HALF_MAP;                // world_y(): its feet are 16 px below the centre

            if(ox < 0 || oy < 0 || ox >= world_columns * CELL || oy >= world_rows * CELL)
            {
                return -1;
            }

            int kx = ox % CELL;
            int ky = oy % CELL;

            if(kx && ky)
            {
                return -1;
            }

            unsigned bits = (world_depth[oy / CELL][ox / CELL][ky ? 1 : 0] >> (2 * (kx + ky))) & 3;
            return bits == 3 ? -1 : int(bits);
        }

        // True when a person standing at (centre x, sprite centre y) is behind something on the top layer.
        // The whole top layer is one picture, so a person can only be in front of all of it or behind all of it.
        // Wherever people walk, the depth audit's table (depth_at()) has the answer, checked pixel by pixel for
        // every character. Elsewhere (a scene's odd spot, sitting on a bench) the boxes decide: behind when the
        // feet are inside an object's box; but when they're behind one thing and in front of another that
        // overlaps their sprite, in front wins (a few pixels of roof under their feet look much better than a
        // missing head).
        bool is_behind_something(const bn::fixed& x, const bn::fixed& y)
        {
            if(int depth = depth_at(x, y); depth >= 0)
            {
                return depth & 1;
            }

            int cx = x.right_shift_integer() + HALF_MAP;
            int x0 = cx - 5;
            int x1 = cx + 5;
            int feet = y.right_shift_integer() + HALF_MAP + FEET_OFFSET;
            int head = feet - 30;
            bool behind = false;

            for(const world_object& o : world_objects)
            {
                if(x0 < o.x1 && x1 > o.x0 && feet > o.top && feet < o.base)
                {
                    behind = true;
                }
                else if(feet >= o.base && head < o.base && cx - 7 < o.x1 && cx + 7 > o.x0)
                {
                    return false;
                }
            }

            return behind;
        }

        // Puts a sprite in front of or behind the top layer (trees, houses ...) for where it stands.
        // Between sprites, Butano only allows a few different z orders ("sort layers"), so people and
        // animals standing still all use z 0, and only the player moves in front (-1) or behind (+1) them.
        void sort_sprite(bn::sprite_ptr& sprite, bool behind)
        {
            sprite.set_bg_priority(behind ? PRIORITY_BEHIND : PRIORITY_IN_FRONT);
        }

        // The pony on its riding lane and the reindeer outside the Roost.
        constexpr int HORSE_X = world_horse.x - HALF_MAP;  // the pony at the riding lane's west end (make_world.py HORSE)
        constexpr int HORSE_Y = world_horse.y - HALF_MAP;  // (hooves on the lane's row; decision 0051)
        constexpr int REFLECTION_HEIGHT = 20;              // the reflection is squashed from 32 to this many pixels
        constexpr int REFLECTION_FADE = 8;                 // frames to fade it in or out
        constexpr int FOOTPRINT_POOL = 10;                 // how many snow footprints exist at once
        constexpr int FOOTPRINT_FRESH_STEPS = 5;           // after this many more steps they turn pale ...
        constexpr int FOOTPRINT_GONE_STEPS = 10;           // ... and after this many they disappear
        constexpr int PRINT_SPARE_SPRITES = 12;            // no new prints with fewer of the 128 sprites left (decision 0113)
        constexpr int TRAIL_POOL = 12;                     // prints left by the pony and Cheng (decision 0052) ...
        constexpr int TRAIL_FRESH_FRAMES = 240;            // ... fresh this long, then pale ...
        constexpr int TRAIL_GONE_FRAMES = 420;             // ... and gone after this long
        constexpr int PRINT_HOOF = 4;                      // world_prints 4-5: a hoofprint, fresh and pale

        // Remembered between visits so you come back where you left off.
        int g_cell_x = -1;
        int g_cell_y = -1;
        int g_dir = DIR_DOWN;

        // The ornament progress (earned tiers, 2 bits per game) the last time the player talked to the
        // guides: when it has changed, a "!" floats over them (they have a new hint). -1 = not set yet.
        int g_hint_key = -1;
        int g_hint_turn = 0;                        // rotates the suggested game between equally good ones
        int g_hint_game = -1;                       // the game the guides suggested last (-1 = none yet)
        int g_outfits_told = 0;                     // snowman outfits already described (a bit each, per power-on)
        int g_postgame_turn = 0;                    // after the ending: rotates the guides' greeting ...
        int g_stats_turn = 0;                       // ... and which game's record "How am I doing?" talks about
        int g_igloo_turn = 0;                       // rotates what the igloo's fisher says (talk_to_igloo)
        int g_jog_index = -1;                       // where Cheng is on his jogging loop (world_jog_route), -1 = not yet
        int g_jog_way = 1;                          // ... and which way round he runs it (+1 / -1)
        int g_cat_turn = 0;                         // rotates what Lillian's cats do when you talk to them
        int g_treat_turn = 0;                       // ... Pepper's treats
        int g_brush_turn = 0;                       // ... Ella brushing the pony
        int g_sneeze_turn = 0;                      // ... Cheng's allergy lines
        int g_easton_turn = 0;                      // ... Easton's lines (decision 0073)
        int g_easton_bites = 0;                     // ... and what he says with his teeth (decision 0079)
        int g_aiden_turn = 0;                       // ... what Aiden says once his snowman is dressed
        int g_easton_greeted = 0;                   // who Easton has run to since power-on (a bit each: Adam, Charly)
        int g_bo_turn = 0;                          // rotates what Bo says once Ma Long is beaten

        // The line said last (its place in the table + 1, 0: none yet), by each person in the tables that have people.
        struct last_lines
        {
            unsigned char own[character_count] = {}, tip[character_count] = {}, snowball[character_count] = {};
            unsigned char bench = 0, hit_back = 0;
        };
        last_lines g_last;

        // Everything the map remembers between visits, back to how it is at power-on (Settings > Reset story,
        // or another save file).
        void forget_map_state()
        {
            g_cell_x = -1;
            g_cell_y = -1;
            g_dir = DIR_DOWN;
            g_hint_key = -1;
            g_hint_turn = 0;
            g_hint_game = -1;
            g_outfits_told = 0;
            g_postgame_turn = 0;
            g_stats_turn = 0;
            g_igloo_turn = 0;
            g_jog_index = -1;
            g_jog_way = 1;
            g_cat_turn = 0;
            g_treat_turn = 0;
            g_brush_turn = 0;
            g_sneeze_turn = 0;
            g_easton_turn = 0;
            g_easton_bites = 0;
            g_aiden_turn = 0;
            g_easton_greeted = 0;
            g_bo_turn = 0;
            g_last = last_lines();
        }

        // Bo only says "Try Hard" once Hard is open.
        bool can_say(const spoken_line& l)
        {
            if(l.when == say_when::BEFORE_MALONG && progress::malong_beaten())
            {
                return false;
            }

            if(l.when == say_when::WITH_BELLS && ! progress::bells_unlocked())
            {
                return false;
            }

            if(l.when == say_when::PLAIN_SNOWMAN)
            {
                progress::snowman_design d = progress::aiden_snowman();

                if(d.hat || d.scarf || d.nose)
                {
                    return false;
                }
            }

            return l.tip != NO_TIP_HARD || progress::level_unlocked(GAME_PINGPONG, 2);
        }

        // The next of `who`'s lines for the player (see spoken_line): they take turns, from a random one on, so none comes
        // twice in a row. nullptr: there's none.
        template<int size>
        const spoken_line* next_line(const spoken_line (&table)[size], int who, unsigned char& last)
        {
            static_assert(size <= 255);
            unsigned you = only(player_character());
            bool for_you = false;

            for(const spoken_line& l : table)
            {
                for_you |= l.who == who && (l.to & you);
            }

            auto fits = [&](const spoken_line& l) {
                return l.who == who && (for_you ? (l.to & you) != 0 : l.to == OTHERS) && can_say(l);
            };

            int count = 0;

            for(const spoken_line& l : table)
            {
                count += fits(l);
            }

            int skip = last || ! count ? 0 : rand_range(0, count - 1);

            for(int k = 0; k < size; ++k)
            {
                int i = (last + k) % size;

                if(fits(table[i]) && skip-- == 0)
                {
                    last = (unsigned char)(i + 1);
                    return &table[i];
                }
            }

            return nullptr;
        }

        // One row of a line, with someone's name for "[n]".
        bn::string<48> with_name(const char* row, int character)
        {
            bn::string<48> text;

            for(; *row; ++row)
            {
                if(*row == '[')
                {
                    text.append(character_name(character));
                    row += 2;       // ("[n]")
                }
                else
                {
                    text.push_back(*row);
                }
            }

            return text;
        }

        // A box with "Bo:" and the line (NOBODY: no speaker).
        void say_line(int who, const spoken_line& l, int named)
        {
            bn::string<48> row1 = with_name(l.line[0], named), row2 = with_name(l.line[1], named);
            bn::string<16> speaker;

            if(who != NOBODY)
            {
                speaker.append(character_name(who));
                speaker.append(":");
            }

            SB_EV("line ", speaker, " ", row1, " / ", row2);
            who == NOBODY ? message(row1, row2) : message(speaker, row1, row2);
        }

        // Someone's own line for you, if they have one. Returns the tip that goes with it (0: the next one).
        int say_own_line(int who)
        {
            const spoken_line* l = next_line(own_lines, who, g_last.own[who]);

            if(l)
            {
                say_line(who, *l, player_character());
            }

            return l ? l->tip : 0;
        }

        // Their next tip, or with `which` their 1st, 2nd ... (the next one if they just said that one)
        void say_tip(int who, int which)
        {
            const spoken_line* tip = nullptr;

            for(const spoken_line& l : tip_lines)
            {
                int number = &l - tip_lines + 1;

                if(l.who == who && --which == 0 && g_last.tip[who] != number)
                {
                    tip = &l;
                    g_last.tip[who] = (unsigned char)number;
                }
            }

            if(! tip)
            {
                tip = next_line(tip_lines, who, g_last.tip[who]);
            }

            if(tip)
            {
                say_line(who, *tip, player_character());
            }
        }

        // What the map does after it closes itself. Each of these needs the whole screen, so the map frees its
        // backgrounds, sprites and labels first; the player's cell and facing are kept and the map is built
        // again afterwards (see run_exit_action()).
        enum class action
        {
            NONE,
            PLAY,               // play game `next_arg`
            CHANGE_CHARACTER,
            ORNAMENTS,          // the ornament screen, cursor on game `next_arg`
            HIGH_SCORES,        // Start > High scores (its text needs more sprites than the living town leaves)
            ENDING,             // the big ending (see start_ending()), or watching it again after the ending
            CREDITS,            // Settings > Credits: the ending's credits roll, then the map again (no progress)
            TITLE,              // Settings > Title Screen: the title, the save files, character select, then the map again
            SAVE_EXIT,          // Settings > Save & Exit: save, then the save files ("Saved! You can switch off now.")
            MULTIPLAYER,        // Settings > Multi-player: save, then the Miyoo closes the game and opens Multi-player (0125)
            RESET,              // Settings > Reset story (confirmed twice): clear the story (records stay), then the
                                // title and character select, and the map plays the intro as on a new cartridge
#ifdef SB_DEV
            DEV,                // dev ROM: the dev menu (Start > Dev)
#endif
        };

        // The Start menu's items, in order (world_map_scene()); "Dev" first, only in the dev ROM; last "Close".
        enum start_menu_item
        {
#ifdef SB_DEV
            START_MENU_DEV,
#endif
            START_MENU_ORNAMENTS, START_MENU_HIGH_SCORES, START_MENU_CHARACTER, START_MENU_SETTINGS
        };

        // Start > Settings' items, in order (settings_menu(), decisions 0064, 0109 and 0125).
        enum settings_item
        {
            SETTINGS_SAVE_EXIT, SETTINGS_MULTIPLAYER, SETTINGS_TITLE, SETTINGS_CREDITS, SETTINGS_RESET, SETTINGS_BACK
        };

        // The earned (or, with `awarded`, the handed-over) tiers of every game, 2 bits per game.
        int progress_key(bool awarded = false)
        {
            int key = 0;

            for(int g = 0; g < GAME_COUNT; ++g)
            {
                key |= (awarded ? progress::awarded_tier(g) : progress::earned_tier(g)) << (g * 2);
            }

            return key;
        }

        // Called when progress::ending_due() (7 Golds handed over and all the presents found, decision 0105): on map start,
        // right after a handover or the last present, or when talking to the guides. The guides are next to the player (or at their spots);
        // `first` / `second` are their names for the speech boxes ("Adam:", "Charly:"; the same name twice when
        // the player is one of them). The map then closes itself exactly like it does for the ornament screen,
        // plays the ending (run_exit_action()) and builds itself again afterwards, now with the star on the
        // tree (play_ending() marks the ending as seen).
        action start_ending(const bn::string_view& first, const bn::string_view& second)
        {
            message(first, "All 7 Golds and every present!", "You did it! What a tree!");
            message(second, "It just needs one more thing:", "the golden star! Come on!");
            return action::ENDING;
        }

        // B on a screen that the Start menu opened goes back to the Start menu (decision 0110). The map has to be built again
        // first, so this is where the menu opens then: its item, or -1.
        int g_menu_return = -1;
        bool g_menu_opened = false;     // the Start menu closed the map (not the tree, a doormat or a story scene)

        bool show_high_scores();

        // Runs what the map closed itself for. The map scene is gone at this point (backgrounds, sprites and
        // labels freed), so the next scene has all the memory.
        void run_exit_action(action next, int arg)
        {
            bool from_menu = g_menu_opened;
            int back_to = -1;       // B was pressed: the Start menu's item to go back to
            g_menu_opened = false;
            g_menu_return = -1;

            switch(next)
            {
            case action::PLAY:
                SB_SCENE_BEGIN(devlog::game_scene_name(arg));
                count_play(arg);        // for "most played" (sb_save.h): one per visit through the door
                game(arg).run();
                panel_clear();
                SB_SCENE_END();
                break;

            case action::CHANGE_CHARACTER:
            {
                int before = player_character();
                SB_SCENE_BEGIN("charselect");
                back_to = character_select_scene() ? int(START_MENU_CHARACTER) : -1;
                SB_SCENE_END();

                // A new character starts at the map's starting spot, as a new player would (Adam's request).
                if(player_character() != before)
                {
                    g_cell_x = -1;
                    g_cell_y = -1;
                    g_dir = DIR_DOWN;
                }
                break;
            }

            case action::ORNAMENTS:
                SB_SCENE_BEGIN("ornaments");
                back_to = show_ornament_screen(arg) ? int(START_MENU_ORNAMENTS) : -1;
                SB_SCENE_END();
                break;

            case action::HIGH_SCORES:
                // Over a plain snowy backdrop: on top of the town, with records in most games, its ~50 text
                // sprites ran out of Butano's 128 sprites / sprite tile sets (Charly's crash on v0.6).
                SB_SCENE_BEGIN("highscores");
                bn::bg_palettes::set_transparent_color(bn::color(28, 30, 31));
                fade_in(1);
                back_to = show_high_scores() ? int(START_MENU_HIGH_SCORES) : -1;
                fade_out(8);
                panel_clear();
                SB_SCENE_END();
                break;

            case action::ENDING:
                SB_SCENE_BEGIN("ending");
                play_ending();
                SB_SCENE_END();
                break;

            case action::CREDITS:
                // Only the credits roll of the ending (sb_ending.h): nothing is marked seen. The map comes back with
                // the player on the same cell.
                SB_SCENE_BEGIN("credits");
                back_to = play_credits() ? int(START_MENU_SETTINGS) : -1;
                SB_SCENE_END();
                break;

            case action::MULTIPLAYER:
            {
                // The Miyoo closes the game here, usually within 7 seconds: the emulator writes the save file every 5.
                // Still here after 20: there's no Multi-player on this machine. No way back before that, or the game
                // would close later in the middle of something.
                SB_SCENE_BEGIN("multiplayer");
                save_write();
                save_ask_multiplayer();
                bn::bg_palettes::set_transparent_color(bn::color(14, 20, 29));
                {
                    snowfall snow(16, 3);
                    label title, line;
                    panel(3, 6, 24, 7);
                    title.set(0, -14, "Saving your game...", text_color::RED, align::CENTER);
                    line.set(0, 6, "Opening Multi-player", text_color::DARK, align::CENTER);
                    fade_in(8);

                    for(int t = 0; t < 60 * 20; ++t)
                    {
                        snow.update();
                        update();
                    }

                    title.clear();
                    line.clear();
                    panel_clear();
                    message("Your game is saved.", "But Multi-player didn't open.", "It needs a Christmas Park Miyoo.");
                    fade_out(8);
                }
                panel_clear();
                back_to = START_MENU_SETTINGS;
                SB_SCENE_END();
                break;
            }

            case action::SAVE_EXIT:
            case action::RESET:
            case action::TITLE:
                if(next == action::SAVE_EXIT)
                {
                    // Everything is in SRAM already (every setter saves at once); write once more, then say so on the
                    // save files' screen. A GBA game can't close the emulator: on the Miyoo, MENU (Onion's GameSwitcher)
                    // or holding POWER closes it, and that's when the emulator writes the .sav / .srm file (0064).
                    save_write();
                }
                else if(next == action::RESET)
                {
                    // The story only (sb_save.h save_reset_story(): records, play counters and settings stay), and
                    // what the map remembers.
                    save_reset_story();
                    forget_map_state();
                }

                // As at power-on (main.cpp): the title (not after Save & Exit), the save files, character select. The map
                // is built again by main()'s loop; after a reset, or in a new file, it plays the intro.
                {
                    int before = player_character();

                    if(opening_scenes(next == action::SAVE_EXIT))
                    {
                        forget_map_state();     // another save file (decision 0089)
                    }

#ifdef SB_DEV
                    if(dev::scenario_pending())
                    {
                        break;      // a scenario picked in the title's dev menu: the map takes it
                    }
#endif

                    // A new character starts at the map's starting spot (as after CHANGE_CHARACTER).
                    if(player_character() != before)
                    {
                        g_cell_x = -1;
                        g_cell_y = -1;
                        g_dir = DIR_DOWN;
                    }
                }
                break;

#ifdef SB_DEV
            case action::DEV:
                // (open_menu() logs "EV scene devmenu" itself; the scene_begin() is for the leak check.)
                SB_SCENE_BEGIN("devmenu");
                dev::open_menu(true);
                back_to = dev::scenario_pending() ? -1 : int(START_MENU_DEV);
                SB_SCENE_END();
                break;
#endif

            default:
                return;
            }

            g_menu_return = from_menu ? back_to : -1;

            // Butano frees a scene's backgrounds at the next frame, so wait one before the map asks for the space
            // (its top layer needs 10 blocks in one piece).
            update();
        }

        char layout_at(int x, int y)
        {
            if(x < 0 || y < 0 || x >= world_columns || y >= world_rows)
            {
                return 'T';
            }

            return world_layout[y][x];
        }

        // Fresh snow under a footprint (8x8) centred on (px, py)? Not the ice or a doormat, and not the paths, front
        // walks and driveways as they're painted (world_paved: a driveway's cells are plain '.' in the layout).
        bool print_on_snow(int px, int py)
        {
            char here = layout_at((px + HALF_MAP) / CELL, (py - 2 + HALF_MAP) / CELL);

            if(here != '.' && here != 'N')
            {
                return false;
            }

            for(int y = py - 3; y <= py + 3; y += 6)
            {
                for(int x = px - 3; x <= px + 3; x += 6)
                {
                    if((world_paved[((y + HALF_MAP) / 8) & 63] >> (((x + HALF_MAP) / 8) & 63)) & 1)
                    {
                        return false;
                    }
                }
            }

            return true;
        }

        bool solid_tile(char c)
        {
            return c == 'T' || c == '#' || c == 'o' || c == 'B' || c == 'H';      // ice ('~') is walkable, but slippery
        }

        int place_at(int x, int y)
        {
            char c = layout_at(x, y);
            return c >= '1' && c < '1' + GAME_COUNT ? c - '1' : -1;
        }

        bn::fixed world_x(int cell_x)
        {
            return cell_x * CELL + CELL / 2 - HALF_MAP;
        }

        bn::fixed world_y(int cell_y)
        {
            // 16x32 character sprites: feet at the bottom of the cell.
            return cell_y * CELL - HALF_MAP;
        }

        // True when the map pixel (x, y) is on the pond's ice (world_pond, an ellipse).
        bool on_ice_pixel(int x, int y)
        {
            int dx = x - world_pond.cx;
            int dy = y - world_pond.cy;
            int rx = world_pond.rx;
            int ry = world_pond.ry;
            return dx * dx * ry * ry + dy * dy * rx * rx <= rx * rx * ry * ry;
        }

        // True when the map pixel (x, y) is in a rock or the fishing hole on the ice ('o' cells).
        bool on_rock_pixel(int x, int y)
        {
            return x >= 0 && y >= 0 && layout_at(x / CELL, y / CELL) == 'o';
        }

        // How many pixels of clear ice there are straight below the map pixel (x, y) (up to `most`): it stops
        // at the shore, and at a rock or the fishing hole. `hit_rock` is set when it stopped at one.
        int ice_below(int x, int y, int most, bool& hit_rock)
        {
            int depth = 0;

            while(depth < most && on_ice_pixel(x, y + depth + 1))
            {
                if(on_rock_pixel(x, y + depth + 1))
                {
                    hit_rock = true;
                    break;
                }

                depth += 2;
            }

            return depth;
        }

        struct npc
        {
            int x, y, character, spot;
            bn::sprite_ptr sprite;
        };

        struct footprint
        {
            bn::sprite_ptr sprite;
            int born;           // the step count when it was made
            bool wide;
        };

        // A print the pony or Cheng leaves in the snow: it ages by time, not by your steps.
        struct trail_print
        {
            bn::sprite_ptr sprite;
            int born;           // frame_count() when it was made
            int frame;          // world_prints: 0 tall, 1 wide, PRINT_HOOF (the pale one is 2 further, or 1 for a hoof)
            bool pale = false;
        };

        // A walk for a guide, cell by cell (the start cell isn't in it).
        constexpr int MAX_PATH = 40;

        struct cell_path
        {
            int length = 0;
            signed char x[MAX_PATH];
            signed char y[MAX_PATH];
        };

        // find_path()'s working memory. Not on the stack (decision 0113): 3 KB on top of the map's scene, a talk and the
        // living town's ticks ran past the end of it.
        BN_DATA_EWRAM_BSS signed char g_path_from[world_columns * world_rows];
        BN_DATA_EWRAM_BSS short g_path_queue[world_columns * world_rows];

        // The shortest walk from (sx, sy) to (tx, ty) over cells where can_walk(x, y) is true (the target too).
        // Returns false if there is none (or it's longer than MAX_PATH).
        template<typename CanWalk>
        bool find_path(int sx, int sy, int tx, int ty, const CanWalk& can_walk, cell_path& path)
        {
            constexpr int cells = world_columns * world_rows;
            constexpr int dx[4] = { 0, 0, -1, 1 };
            constexpr int dy[4] = { 1, -1, 0, 0 };
            signed char (&came_from)[cells] = g_path_from;      // -1 unvisited, 4 start, else the step (0..3) that got here
            short (&queue)[cells] = g_path_queue;
            int head = 0, tail = 0;

            for(signed char& c : came_from)
            {
                c = -1;
            }

            path.length = 0;

            if(sx == tx && sy == ty)
            {
                return true;
            }

            came_from[sy * world_columns + sx] = 4;
            queue[tail++] = short(sy * world_columns + sx);

            while(head < tail)
            {
                int cell = queue[head++];

                if(cell == ty * world_columns + tx)
                {
                    // Count the steps back to the start, then write them in walking order.
                    int length = 0;

                    for(int c = cell; came_from[c] != 4; ++length)
                    {
                        int d = came_from[c];
                        c -= dy[d] * world_columns + dx[d];
                    }

                    if(length > MAX_PATH)
                    {
                        return false;
                    }

                    path.length = length;

                    for(int c = cell, i = length - 1; i >= 0; --i)
                    {
                        path.x[i] = static_cast<signed char>(c % world_columns);
                        path.y[i] = static_cast<signed char>(c / world_columns);
                        int d = came_from[c];
                        c -= dy[d] * world_columns + dx[d];
                    }

                    return true;
                }

                int x = cell % world_columns;
                int y = cell / world_columns;

                for(int d = 0; d < 4; ++d)
                {
                    int nx = x + dx[d];
                    int ny = y + dy[d];

                    if(nx < 0 || ny < 0 || nx >= world_columns || ny >= world_rows)
                    {
                        continue;
                    }

                    int next = ny * world_columns + nx;

                    if(came_from[next] < 0 && can_walk(nx, ny))
                    {
                        came_from[next] = static_cast<signed char>(d);
                        queue[tail++] = short(next);
                    }
                }
            }

            return false;
        }

        int stand_frame(int dir)
        {
            return dir == DIR_DOWN ? FRAME_DOWN : dir == DIR_UP ? FRAME_UP : FRAME_SIDE;
        }

        // The direction to face to look from one cell towards another.
        int direction_towards(int from_x, int from_y, int to_x, int to_y)
        {
            int dx = to_x - from_x;
            int dy = to_y - from_y;

            if(bn::abs(dx) >= bn::abs(dy) && dx != 0)
            {
                return dx < 0 ? DIR_LEFT : DIR_RIGHT;
            }

            return dy < 0 ? DIR_UP : DIR_DOWN;
        }

        // A cell of the big Christmas tree in the middle of town (face it and press A for the ornament screen).
        bool tree_cell(int x, int y)
        {
            return layout_at(x, y) == 'B' && bn::abs(x - world_tree_front.x) <= 2 && y < world_tree_front.y &&
                   y >= world_tree_front.y - 6;
        }

        bool same_text(const char* a, const char* b)
        {
            while(*a && *a == *b)
            {
                ++a;
                ++b;
            }

            return *a == *b;
        }

        int character_named(const char* name)
        {
            for(int c = 0; c < character_count; ++c)
            {
                if(same_text(character_name(c), name))
                {
                    return c;
                }
            }

            return -1;
        }

        // The NPC role of a townsfolk spot (world_npc_spots): the role whose default person is the spot's favourite
        // (make_world.py NPC_SPOTS: each family house's spots and Billy's igloo). -1 for a spot with no favourite.
        int spot_role(int spot)
        {
            const char* fav = world_npc_spots[spot].favourite;
            int c = fav ? character_named(fav) : -1;
            return c >= 0 ? npc_role_of(c) : -1;
        }

        // Who stands at every townsfolk spot (-1 = nobody), by the NPC role table (sb_characters.h, decision 0075):
        // everyone is at their own spot and yours is empty. Playing as Billy, Lillian fishes at the igloo and her spot is
        // the empty one. The guides are placed by guide_roles. A spot with no role (none today) gets whoever is left.
        void assign_people(int player, int (&who_at_spot)[world_npc_spot_count])
        {
            bool used[character_count] = {};
            used[player] = true;

            for(int role : guide_roles)
            {
                if(int c = npc_role_filler(role, player); c >= 0)
                {
                    used[c] = true;
                }
            }

            for(int s = 0; s < world_npc_spot_count; ++s)
            {
                int role = spot_role(s);
                int c = role >= 0 ? npc_role_filler(role, player) : -1;
                who_at_spot[s] = c >= 0 && ! used[c] ? c : -1;

                if(who_at_spot[s] >= 0)
                {
                    used[who_at_spot[s]] = true;
                }
            }

            int next = 0;

            for(int s = 0; s < world_npc_spot_count; ++s)
            {
                if(spot_role(s) >= 0)
                {
                    continue;
                }

                while(next < character_count && used[next])
                {
                    ++next;
                }

                if(next < character_count)
                {
                    who_at_spot[s] = next;
                    used[next] = true;
                }
            }
        }

        // Drops the holder's name from a compact record ("Med Clear 23.5s  Charly" -> "Med Clear 23.5s"), for
        // where even the compact record is too wide.
        void drop_holder_name(bn::string<40>& compact_record)
        {
            for(int c = compact_record.size() - 2; c > 0; --c)
            {
                if(compact_record[c] == ' ' && compact_record[c + 1] == ' ')
                {
                    compact_record.resize(c);
                    return;
                }
            }
        }

        // Ice Fishing keeps one record, with no levels (docs/decisions/0009-record-slots.md: FISHING_BEST). The old
        // Ice Fishing (on main until team F's rewrite lands) still describes three levels, so its record reads
        // "Easy 120 by Ella": the High scores screen and "How am I doing?" show its one record without a level.
        // Once the new game is in, its own best_text already says that and this changes nothing.
        bool fishing_names_levels(int g)
        {
            return g == GAME_FISHING && game_level_records(g).levels > 0;
        }

        // A game's best record in one line (the hardest level with a record first): "Hard 41.3s by Adam", or
        // "Hard 41.3s  Adam" when compact. Empty if there's none yet. For the High scores list and the guides.
        bn::string<40> record_summary(int g, bool compact)
        {
            if(fishing_names_levels(g))
            {
                bn::string<40> text;
                int value = extra_score(record_slot::FISHING_BEST);

                if(value > 0)
                {
                    text.append(to_text(value));
                    text.append(compact ? "  " : " by ");
                    text.append(extra_name(record_slot::FISHING_BEST));
                }

                return text;
            }

            return best_record_text(g, compact);
        }

        bool show_high_scores()     // true: B closed it
        {
#ifdef SBT_CORE_LONG_RECORDS
            // The widest realistic records, held by the widest names (Alyssa and Cherry), on every level up to
            // SBT_CORE_LONG_RECORDS (the hardest one with a record is the one shown). The bare switch (= 1, Medium)
            // has the widest long form, for the doormat box ("Medium 12 knocked by Alyssa"); =0 (Easy) the
            // widest compact form, for this list ("Easy 12 knocked  Alyssa"); =2 fills every level, for the
            // details page (A on a game). Use a new save: records only go up.
            constexpr int top_level = SBT_CORE_LONG_RECORDS;
            submit_score(GAME_FLAPPY, 99999, 9);                                  // Alyssa
            submit_score(GAME_CLIMB, 99999, 9);                                   // Gingerbread Jump "99999 m  Alyssa"

            for(int level = 0; level <= top_level; ++level)
            {
                submit_extra(record_slot::PINGPONG_FIRST + level, win_tally_max, 9);   // "255 wins"
                submit_extra(record_slot::SNOWBALL_FIRST + level, 99999, 4);          // Snowball Fight, Cherry
            }


            while(progress::malong_wins_of(player_character()) < 99)                   // (Ma Long "99 wins", you)
            {
                progress::set_malong_beaten();
            }

            submit_extra(record_slot::FISHING_BEST, 99999, 4);                         // Ice Fishing, Cherry
            // The other modes (shown on the second page once the games return them through mode_record). Snow Dash's
            // Endless is its only record (decision 0030), so it shows on the first page.
            submit_extra(record_slot::SLED_ENDLESS, 99999, 9);
            submit_extra(record_slot::SNOWBALL_ENDLESS, 99999, 4);
            submit_extra(record_slot::HORSE_ENDLESS, 99999, 4);
#endif
            return high_scores_screen();        // (sb_scores.h, decision 0090)
        }

#ifdef SB_DEV
        int g_dev_settings_opened = 0;        // dev ROM: the auto tour checks that its SETTINGS step got here
#endif

        // A question over the map: up to three lines in a box at the top and the choices below it (the first one
        // is picked at the start, so put "No" first: a quick A never says yes). Returns the chosen index (B = `cancel`).
        int ask(const bn::string_view& line1, const bn::string_view& line2, const bn::string_view& line3,
                const bn::span<const bn::string_view>& choices, int cancel = 0)
        {
            constexpr int x = 1, y = 2, w = 28, h = 7;
            panel(x, y, w, h);
            label l1, l2, l3;
            l1.set(0, -52, line1, text_color::RED, align::CENTER);
            l2.set(0, -38, line2, text_color::DARK, align::CENTER);
            l3.set(0, -24, line3, text_color::DARK, align::CENTER);
            int choice = menu(9, 10, choices, 0, true);
            l1.clear();
            l2.clear();
            l3.clear();
            panel_clear();
            return choice < 0 ? cancel : choice;
        }

        // Start > Settings (decisions 0064, 0109 and 0125): Save & Exit, Multi-player, Title Screen, Credits, Reset story (asked twice), Back.
        // Returns what the map closes itself for (run_exit_action()), or NONE: Back or B, to the Start menu. "No" (or B)
        // to the reset comes back here. START: NONE too, with `closed` set (to the map). `choice`: the item it opens on.
        action settings_menu(int choice, bool& closed)
        {
            SB_DEV_ONLY(++g_dev_settings_opened;)
            constexpr bn::string_view items[] = { "Save & Exit", "Multi-player", "Title Screen", "Credits", "Reset story", "Back" };

            while(true)
            {
                choice = menu(15, 1, items, choice, true, nullptr, true);

                switch(choice)
                {
                case SETTINGS_SAVE_EXIT:
                    return action::SAVE_EXIT;

                case SETTINGS_MULTIPLAYER:
                    return action::MULTIPLAYER;

                case SETTINGS_TITLE:
                    return action::TITLE;

                case SETTINGS_CREDITS:
                    return action::CREDITS;

                case SETTINGS_RESET:
                    break;

                default:
                    closed = choice == MENU_START;
                    return action::NONE;
                }

                constexpr bn::string_view first[] = { "No, keep it", "Yes, play again" };
                constexpr bn::string_view second[] = { "No!", "Yes, start over" };

                if(ask("Reset story?", "Play the story again?", "Your high scores stay.", first) == 1 &&
                   ask("Are you really sure?", "Ornaments, presents and the", "whole story start over.", second) == 1)
                {
                    SB_EV("settings reset confirmed");
                    return action::RESET;
                }
            }
        }

#ifdef SB_DEV
        // ============================================================================================ dev ROM
        // Everything below (to the matching #endif) exists only in christmas_park_dev.gba.

        // ---- scenarios (sb_dev.h): sb_dev.cpp has set the state; the map puts the player in place and plays it.
        dev::scenario g_dev_scenario = dev::scenario::NONE;     // the one being played (until its key moment)
        int g_dev_handovers = 0;                                // ornaments hung since it started

        // "scenario_<name>" for SB_SHOT.
        bn::string<32> scenario_shot_name(dev::scenario s, const char* suffix = "")
        {
            bn::string<32> name("scenario_");
            name.append(dev::scenario_name(s));
            name.append(suffix);
            return name;
        }

        bool find_doormat(int game_id, int& x, int& y)
        {
            for(int cy = 0; cy < world_rows; ++cy)
            {
                for(int cx = 0; cx < world_columns; ++cx)
                {
                    if(world_layout[cy][cx] == '1' + game_id)
                    {
                        x = cx;
                        y = cy;
                        return true;
                    }
                }
            }

            return false;
        }

        void find_start_cell(int& x, int& y)
        {
            for(int cy = 0; cy < world_rows; ++cy)
            {
                for(int cx = 0; cx < world_columns; ++cx)
                {
                    if(world_layout[cy][cx] == 'P')
                    {
                        x = cx;
                        y = cy;
                    }
                }
            }
        }

        // Where a scenario starts (g_cell_x, g_cell_y, g_dir), set before the map builds itself.
        void place_for_scenario(dev::scenario s)
        {
            using dev::scenario;
            int x = -1, y = -1, d = DIR_DOWN;
            int game_id = dev::scenario_game(s);
            int present = dev::scenario_present(s);

            if(game_id >= 0)
            {
                // On the game's doormat, facing out: just like coming back from that game.
                find_doormat(game_id, x, y);
            }
            else if(s == scenario::ICE && present >= 0)
            {
                // On the shore where the pond puzzle starts (make_world.py check_ice(), decision 0037), facing the
                // first slide: world_ice_moves in order (today "LURDLUR", decision 0045) pick up the present on the ice.
                x = world_ice_start.x;
                y = world_ice_start.y;
                char first = world_ice_moves[0];
                d = first == 'L' ? DIR_LEFT : first == 'R' ? DIR_RIGHT : first == 'U' ? DIR_UP : DIR_DOWN;
            }
            else if(present >= 0)
            {
                // Next to the present, facing it (one step or A collects it).
                constexpr int dirs[4] = { DIR_RIGHT, DIR_LEFT, DIR_DOWN, DIR_UP };
                int px = world_present_spots[present].x;
                int py = world_present_spots[present].y;

                for(int from : dirs)
                {
                    int nx = px + (from == DIR_LEFT ? -1 : from == DIR_RIGHT ? 1 : 0);
                    int ny = py + (from == DIR_UP ? -1 : from == DIR_DOWN ? 1 : 0);
                    char c = layout_at(nx, ny);

                    if(! solid_tile(c) && c != '~' && c != 'N')
                    {
                        x = nx;
                        y = ny;
                        d = direction_towards(nx, ny, px, py);
                        break;
                    }
                }
            }
            else if(s == scenario::IGLOO || s == scenario::KING_CAUGHT || s == scenario::KING_HUNT)
            {
                // Right above the igloo's fisher, facing them: A talks to them.
                x = world_igloo_fisher_spot.x;
                y = world_igloo_fisher_spot.y - 1;
                d = DIR_DOWN;
            }
            else if(s == scenario::DOORS)
            {
                // Right below the Wang family's front door, facing it (decision 0047).
                for(const world_family_door& door : world_family_doors)
                {
                    if(bn::string_view(door.family) == "Wang")
                    {
                        x = door.x;
                        y = door.y + 1;
                        d = DIR_UP;
                    }
                }
            }
            else if(s == scenario::EASTON)
            {
                // On the left of Easton's patch, facing its middle, where he sits (as Aiden he starts there too).
                x = world_easton_patch.x0;
                y = world_easton_patch.y0 + 1;
                d = DIR_RIGHT;
            }
            else if(s == scenario::LOOKS)
            {
                x = world_look_spots[0].x;
                y = world_look_spots[0].y;
            }
            else if(s == scenario::PRESENTS_ALL)
            {
                // A step in front of the tree, facing it: the pile of presents is in plain sight.
                x = world_tree_front.x;
                y = world_tree_front.y + 1;
                d = DIR_UP;
            }
            else if(s == scenario::POST_ENDING || s == scenario::OLD_ENDING)
            {
                // Right below a guide, facing them: A starts the post-game talk (Charly, or Adam when the player
                // is Charly). The tree is a step away.
                int g = character_named(guide_names[1]) == player_character() ? 0 : 1;
                x = world_guide_spots[g].x;
                y = world_guide_spots[g].y + 1;
                d = DIR_UP;
            }

            if(x < 0)
            {
                find_start_cell(x, y);      // intro, adam, charly, tour: where a new save starts
            }

#if defined(SBT_MAP_START_X) && defined(SBT_MAP_START_Y)
            // Dev ROM, USERFLAGS="-DSBT_MAP_START_X=<cell> -DSBT_MAP_START_Y=<cell> [-DSBT_MAP_START_DIR=0..3]": the
            // scenario's state, but start on this cell instead (to drive one spot in the harness, e.g. the pony ride,
            // or the igloo's plaque from below with SCENARIO=kingcaught). DIR: 0 down, 1 up, 2 left, 3 right.
            x = SBT_MAP_START_X;
            y = SBT_MAP_START_Y;
#ifdef SBT_MAP_START_DIR
            d = SBT_MAP_START_DIR == 1 ? DIR_UP : SBT_MAP_START_DIR == 2 ? DIR_LEFT :
                SBT_MAP_START_DIR == 3 ? DIR_RIGHT : DIR_DOWN;
#endif
#endif

            g_cell_x = x;
            g_cell_y = y;
            g_dir = d;

            // The guides' "!" starts afresh, as after power-on (the scenario replaced the progress). "Medium just
            // opened" too: in play the Bronze's handover said that Medium opened, so it isn't news (hand_over()).
            g_hint_key = -1;
            g_hint_game = -1;

            g_dev_scenario = s;
            g_dev_handovers = 0;
            SB_EV("dev scenario ", dev::scenario_name(s), " at ", x, ",", y);
        }

#ifdef SBT_MAP_SCENE_AUDIT
        const char* audit_scene = "town";

#if SBT_MAP_SCENE_AUDIT == 2
        // The sweep: every scene people walk in, as every character, one after the other. The script only has to tap B (text
        // boxes). Each ends a second after the walk loop starts again, with "SHOT audit_<scene>_<name>_after".
        constexpr dev::scenario audit_scenes[] = {
            dev::scenario::INTRO, dev::scenario::HANDOVER_FLAPPY, dev::scenario::HANDOVER_PINGPONG, dev::scenario::HANDOVER_SLED,
            dev::scenario::HANDOVER_CATCH, dev::scenario::HANDOVER_FISHING, dev::scenario::HANDOVER_HORSE,
            dev::scenario::HANDOVER_SNOWBALL, dev::scenario::KING_BAIT, dev::scenario::KING_FRESH, dev::scenario::MALONG,
            dev::scenario::SKIS, dev::scenario::BELLS };
        constexpr int audit_scene_count = int(sizeof(audit_scenes) / sizeof(audit_scenes[0]));
        int audit_run = -1;         // player * audit_scene_count + scene

        bool audit_next()
        {
            if(++audit_run >= audit_scene_count * character_count)
            {
                SB_EV("scene audit done");
                return false;
            }

            dev::start_scenario(audit_scenes[audit_run % audit_scene_count]);
            set_player_character(audit_run / audit_scene_count);
            SB_EV("scene audit ", dev::scenario_name(audit_scenes[audit_run % audit_scene_count]), " as ",
                  character_name(player_character()));
            return true;
        }
#endif
#endif

        // ---- the auto tour (SCENARIO=tour): walks to every door, enters each game and leaves it, opens every
        // Start menu screen and the ornament screen at the tree, slides on the ice. It presses the buttons itself:
        // a Butano update callback (runs inside every bn::core::update(), before the keypad is read) writes one
        // frame of keypad commands (bn::keypad_manager::init above) per frame, so it reaches every screen.
        // Who decides the buttons, first match wins:
        //   1. a queued key script (Start menu, entering a game, ...), which may also log SB_SHOT lines;
        //   2. the map loop (tour_tick in world_map_scene(): walking with a BFS, starting the scripts);
        //   3. otherwise (a text box, a game's intro, any other screen): B every 8 frames, which closes text boxes,
        //      cancels menus and leaves every game's intro and screen back to the map.
        namespace tour
        {
            enum kind { GAME, HIGH_SCORES, ORNAMENTS, CHARACTER, CREDITS, TITLE, SAVE_EXIT, SETTINGS, DEVMENU, TREE, ICE };

            struct step_def
            {
                kind what;
                int arg;
                const char* name;
                const char* shot;
            };

            constexpr step_def steps[] = {
                { GAME, 0, "game0", "tour_game0" },
                { GAME, 1, "game1", "tour_game1" },
                { GAME, 2, "game2", "tour_game2" },
                { GAME, 3, "game3", "tour_game3" },
                { GAME, 4, "game4", "tour_game4" },
                { GAME, 5, "game5", "tour_game5" },
                { GAME, 6, "game6", "tour_game6" },
                { HIGH_SCORES, 0, "high_scores", "tour_high_scores" },
                { ORNAMENTS, 0, "start_ornaments", "tour_ornaments" },
                { CHARACTER, 0, "character", "tour_character" },
                { CREDITS, 0, "credits", "tour_credits" },
                { TITLE, 0, "title", "tour_title" },
                { SAVE_EXIT, 0, "save_exit", "tour_save_exit" },
                { SETTINGS, 0, "settings", "tour_settings" },
                { DEVMENU, 0, "devmenu", "tour_devmenu" },
                { TREE, 0, "tree", "tour_tree" },
                { ICE, 0, "ice", "tour_ice" },
            };

            constexpr int STEP_COUNT = int(sizeof(steps) / sizeof(steps[0]));
            constexpr int LEG_FRAMES = 2400;        // a walk (or an in-map step) longer than this is stuck
            constexpr int AWAY_FRAMES = 3600;       // off the map (a game, a screen) longer than this is stuck
            constexpr int KEY_FRAMES = 2048;        // frames of keypad commands per bn::keypad_manager::init()

            enum phase { START, WALK, QUEUED, AWAY, SLIDE };

            struct key_step
            {
                unsigned short keys;
                unsigned short frames;
                const char* shot;
            };

            struct state
            {
                bool active = false;
                int step = 0;
                phase now = START;
                int frame = 0;
                int leg_start = 0;
                int last_map_tick = 0;
                bool away_warned = false;
                int map_builds = 0;
                int builds_at_action = 0;
                int stuck = 0;
                int done_steps = 0;
                int target_x = 0, target_y = 0;
                bool slid = false;
                int ice_move = 0;                   // ICE: the next slide of world_ice_moves
                const char* want_scene = nullptr;   // AWAY: the scene the step must reach (e.g. "game:3")
                bool saw_scene = false;             // ... and whether it was seen while away
                const int* queued_counter = nullptr;    // QUEUED: the screen's "opened" counter ...
                int queued_at_action = 0;               // ... when the script started (it must have gone up)
                int details_at_action = 0;              // HIGH_SCORES: g_dev_high_scores_details then (the same)
                unsigned map_keys = 0;
                bool map_keys_set = false;
                key_step queue[40];
                int queue_length = 0;
                int queue_pos = 0;
                int queue_left = 0;
            };

            state g;
            BN_DATA_EWRAM_BSS char key_buffer[KEY_FRAMES * 2];
            int key_pos = KEY_FRAMES;           // (init at the first frame)
            BN_DATA_EWRAM_BSS unsigned char dist[world_columns * world_rows];   // BFS steps to the target

            constexpr unsigned KEY_A = unsigned(bn::keypad::key_type::A);
            constexpr unsigned KEY_B = unsigned(bn::keypad::key_type::B);
            constexpr unsigned KEY_START = unsigned(bn::keypad::key_type::START);
            constexpr unsigned KEY_RIGHT = unsigned(bn::keypad::key_type::RIGHT);
            constexpr unsigned KEY_LEFT = unsigned(bn::keypad::key_type::LEFT);
            constexpr unsigned KEY_UP = unsigned(bn::keypad::key_type::UP);
            constexpr unsigned KEY_DOWN = unsigned(bn::keypad::key_type::DOWN);

            unsigned dir_key(int d)
            {
                return d == DIR_LEFT ? KEY_LEFT : d == DIR_RIGHT ? KEY_RIGHT : d == DIR_UP ? KEY_UP : KEY_DOWN;
            }

            // The key for slide i of the pond puzzle's solution (world_ice_moves: "L", "R", "U", "D").
            unsigned ice_move_key(int i)
            {
                char c = world_ice_moves[i];
                return c == 'L' ? KEY_LEFT : c == 'R' ? KEY_RIGHT : c == 'U' ? KEY_UP : KEY_DOWN;
            }

            // The buttons for the keypad update of this bn::core::update().
            void write_keys(unsigned keys)
            {
                // A new init() forgets the held keys (one frame could see a "pressed" again), so do it while
                // nothing is held if there is room left.
                if(key_pos >= KEY_FRAMES || (key_pos >= KEY_FRAMES - 256 && keys == 0))
                {
                    for(char& c : key_buffer)
                    {
                        c = '0';
                    }

                    bn::keypad_manager::init(bn::string_view(key_buffer, KEY_FRAMES * 2));
                    key_pos = 0;
                }

                key_buffer[key_pos * 2] = char('0' + (keys & 31));
                key_buffer[key_pos * 2 + 1] = char('0' + ((keys >> 5) & 31));
                ++key_pos;
            }

            void push(unsigned keys, int frames, const char* shot = nullptr)
            {
                if(g.queue_length < int(sizeof(g.queue) / sizeof(g.queue[0])))
                {
                    g.queue[g.queue_length++] = { static_cast<unsigned short>(keys),
                                                  static_cast<unsigned short>(frames), shot };
                }
            }

            void new_queue()
            {
                g.queue_length = 0;
                g.queue_pos = 0;
                g.queue_left = 0;
            }

            void run_queue()
            {
                g.queue_pos = 0;
                g.queue_left = g.queue_length > 0 ? g.queue[0].frames : 0;
            }

            bool queue_running()
            {
                return g.queue_pos < g.queue_length;
            }

            void frame()
            {
                if(! g.active)
                {
                    return;
                }

                ++g.frame;
                unsigned keys = 0;

                if(g.now == AWAY && g.want_scene && ! g.saw_scene &&
                   bn::string_view(devlog::current_scene()) == bn::string_view(g.want_scene))
                {
                    g.saw_scene = true;
                }

                if(queue_running())
                {
                    key_step& k = g.queue[g.queue_pos];

                    if(k.shot && g.queue_left == k.frames)
                    {
                        SB_SHOT(k.shot);
                    }

                    keys = k.keys;
                    g.map_keys_set = false;

                    if(--g.queue_left <= 0)
                    {
                        ++g.queue_pos;
                        g.queue_left = queue_running() ? g.queue[g.queue_pos].frames : 0;
                    }
                }
                else if(g.map_keys_set)
                {
                    keys = g.map_keys;
                    g.map_keys_set = false;
                }
                else if(g.frame % 8 == 0)
                {
                    keys = KEY_B;
                }

                if(! g.away_warned && g.frame - g.last_map_tick > AWAY_FRAMES)
                {
                    g.away_warned = true;
                    ++g.stuck;
                    BN_LOG("CHECK FAIL tour stuck ", g.step < STEP_COUNT ? steps[g.step].name : "end",
                           " away from the map for ", AWAY_FRAMES, " frames (scene ", devlog::current_scene(), ")");
                }

                write_keys(keys);
            }

            void start()
            {
                g = state();
                g.active = true;
                key_pos = KEY_FRAMES;
                bn::core::set_update_callback(frame);
                SB_EV("dev tour start, ", STEP_COUNT, " steps");
                SB_EV("dev tour step 0 ", steps[0].name);
            }

            void stop()
            {
                g.active = false;
                bn::core::set_update_callback(nullptr);
                bn::keypad_manager::init(bn::string_view());        // the real buttons again
            }

            void next_step(bool ok)
            {
                g.done_steps += ok;
                ++g.step;
                g.now = START;
                g.leg_start = g.frame;
                g.slid = false;

                if(g.step < STEP_COUNT)
                {
                    SB_EV("dev tour step ", g.step, " ", steps[g.step].name);
                }
            }

            void fail(const char* why)
            {
                ++g.stuck;
                BN_LOG("CHECK FAIL tour stuck ", steps[g.step].name, " ", why);
                next_step(false);
            }
        }
#endif
    }

    namespace
    {
    // The map itself (everything but the scene it opens next). Its own function, never inlined, so its big stack frame
    // (all the map's locals) is gone before run_exit_action() starts a game: a game used to run on top of it, and with
    // living town 2's extra locals Snow Dash's deep stack ran out (decision 0048).
    [[gnu::noinline]] void world_map_run(action& next, int& next_arg)
    {

#ifdef SB_DEV
        // A scenario picked in the dev menu (or compiled in with SCENARIO=<name>): its state is set, put the
        // player in place; the map then plays it the normal way (intro, handover, ending ...).
        dev::scenario dev_started = dev::take_pending_scenario();

        if(dev_started != dev::scenario::NONE)
        {
            place_for_scenario(dev_started);
#if defined(SBT_MAP_LOOKS_TREE) && defined(SBT_MAP_PRESENTS)
            // The tree tour with exactly the first SBT_MAP_PRESENTS presents found (the looks scenario has its own two).
            for(int present = 0; present < world_present_count; ++present)
            {
                progress::dev_set_present_found(present, present < SBT_MAP_PRESENTS);
            }
#endif

            if(dev_started == dev::scenario::TOUR)
            {
                tour::start();
            }
        }

        ++tour::g.map_builds;
#endif

        if(g_cell_x < 0)
        {
            for(int y = 0; y < world_rows; ++y)
            {
                for(int x = 0; x < world_columns; ++x)
                {
                    if(world_layout[y][x] == 'P')
                    {
                        g_cell_x = x;
                        g_cell_y = y;
                    }
                }
            }
        }

        {
            bn::bg_palettes::set_transparent_color(bn::color(30, 30, 31));
            bn::camera_ptr camera = bn::camera_ptr::create(0, 0);
            bn::regular_bg_ptr map = bn::regular_bg_items::world_map.create_bg(0, 0);
            map.set_priority(GROUND_PRIORITY);
            map.set_camera(camera);
            bn::regular_bg_ptr top_layer = bn::regular_bg_items::world_top.create_bg(0, 0);
            top_layer.set_priority(TOP_LAYER_PRIORITY);
            top_layer.set_camera(camera);

            const bn::sprite_item& player_item = character_sprite(player_character());
            bn::sprite_ptr player = player_item.create_sprite(world_x(g_cell_x), world_y(g_cell_y));
            player.set_camera(camera);
            sort_sprite(player, is_behind_something(player.x(), player.y()));

            // The rest of the family stands around town, each by their own home (make_world.py NPC_SPOTS).
            bn::vector<npc, max_npcs> npcs;
            int who_at_spot[world_npc_spot_count];
            assign_people(player_character(), who_at_spot);

            for(int s = 0; s < world_npc_spot_count; ++s)
            {
                if(who_at_spot[s] >= 0)
                {
                    int x = world_npc_spots[s].x;
                    int y = world_npc_spots[s].y;
                    bn::sprite_ptr sprite = character_sprite(who_at_spot[s]).create_sprite(world_x(x), world_y(y));
                    sprite.set_camera(camera);
                    sort_sprite(sprite, is_behind_something(sprite.x(), sprite.y()));
                    npcs.push_back({ x, y, who_at_spot[s], s, sprite });
                }
#ifdef SB_DEV
                if(spot_role(s) == npc_role::IGLOO_FISHER)
                {
                    SB_EV("igloo fisher ", who_at_spot[s] >= 0 ? character_name(who_at_spot[s]) : "nobody",
                          npc_role_stood_in(npc_role::IGLOO_FISHER, player_character()) ? " (stand-in)" : "");
                }
#endif
            }

            // Adam and Charly by the tree (unless one of them is you).
            npc* guides[2] = { nullptr, nullptr };

            for(int g = 0; g < 2; ++g)
            {
                int c = npc_role_filler(guide_roles[g], player_character());

                if(c >= 0)
                {
                    int x = world_guide_spots[g].x;
                    int y = world_guide_spots[g].y;
                    bn::sprite_ptr sprite = character_sprite(c).create_sprite(world_x(x), world_y(y));
                    sprite.set_camera(camera);
                    sort_sprite(sprite, is_behind_something(sprite.x(), sprite.y()));
                    npcs.push_back({ x, y, c, world_npc_spot_count + g, sprite });
                    guides[g] = &npcs.back();       // (the vector never grows past max_npcs, so this stays valid)
                }
            }

            // The ornaments the guides have hung on the big tree (and the star, after the ending). They hang on
            // the tree's top layer (same BG priority, sprites win the tie), so a player behind the tree (BG
            // priority 3) is behind them too, and people in front of the tree (z 0 / -1) are in front of them.
            constexpr int ORNAMENT_Z = 2;
            bn::vector<bn::sprite_ptr, GAME_COUNT + 1> ornaments;
            bn::vector<int, GAME_COUNT + 1> gold_ornaments;     // which of `ornaments` sparkle
            int sparkle_timer = 60;                 // (their sparkle is the `effect` sprite, lent)
            bool sparkle_on = false;

            auto hang_ornaments = [&]() {
                ornaments.clear();
                gold_ornaments.clear();

                auto hang = [&](int x, int y, int frame, bool gold) {
                    bn::sprite_ptr sprite = bn::sprite_items::world_ornaments.create_sprite(
                                x - HALF_MAP, y - HALF_MAP, frame);
                    sprite.set_camera(camera);
                    sprite.set_bg_priority(TOP_LAYER_PRIORITY);
                    sprite.set_z_order(ORNAMENT_Z);

                    if(gold)
                    {
                        gold_ornaments.push_back(ornaments.size());
                    }

                    ornaments.push_back(sprite);
                };

                for(int g = 0; g < GAME_COUNT; ++g)
                {
                    if(int tier = progress::awarded_tier(g); tier > 0)
                    {
                        hang(world_tree_hooks[g].x, world_tree_hooks[g].y, g * 3 + tier - 1, tier == progress::TIER_GOLD);
                    }
                }

                if(progress::ending_seen())
                {
                    hang(world_tree_star.x, world_tree_star.y, 22, true);
                }
            };

            hang_ornaments();

            // The presents found so far, under the tree (it starts bare): present i at world_tree_present_slots[i], in
            // its smaller pile frame (PILE_FRAME + i). Living town (decision 0039): the pile sits on the ground at the
            // foot of the tree ENTIRELY below the lowest branches and between the guides (depth_audit.py checks every
            // box pixel against the top layer and the guides), so it can't cover a branch or anyone's head whatever
            // the draw order. It's between the two map layers (BG priority 3, z 2, the pair the footprints and the ice
            // reflection use: no new sort layer): in front of the ground and the trunk (make_world.py puts the trunk
            // on the ground layer), and behind everyone, since every person and animal on the map uses z -1 .. 1. The
            // slots go back row first, and each one is put above the ones before it, so the front row is in front.
            bn::optional<bn::sprite_ptr> tree_presents[world_present_count];

            auto place_tree_present = [&](int i) {
                if(! tree_presents[i])
                {
                    bn::sprite_ptr sprite = bn::sprite_items::world_fx.create_sprite(
                                world_tree_present_slots[i].x - HALF_MAP, world_tree_present_slots[i].y - HALF_MAP,
                                PILE_FRAME + i);
                    sprite.set_camera(camera);
                    sprite.set_bg_priority(GROUND_PRIORITY);
                    sprite.set_z_order(2);
                    tree_presents[i] = sprite;
                }

                for(bn::optional<bn::sprite_ptr>& tree_present : tree_presents)
                {
                    if(tree_present)
                    {
                        tree_present->put_above();
                    }
                }
            };

            for(int i = 0; i < world_present_count; ++i)
            {
                if(progress::present_found(i))
                {
                    place_tree_present(i);
                }
            }

            // "!" over the guides when they have something to say (bobbing gently).
            bn::sprite_ptr bubbles[2] = {
                bn::sprite_items::world_fx.create_sprite(0, 0, 2),
                bn::sprite_items::world_fx.create_sprite(0, 0, 2)
            };

            for(bn::sprite_ptr& bubble : bubbles)
            {
                bubble.set_camera(camera);
                bubble.set_bg_priority(1);
                bubble.set_z_order(-1);
                bubble.set_visible(false);
            }

            bool scripted = false;      // the guides are busy (intro, handover): no "!"

            // The pony on its riding lane, and the reindeer outside the Roost.
            // (it rests at the lane's west end, by Ella; decision 0051)
            bn::sprite_ptr horse = bn::sprite_items::world_horse.create_sprite(world_horse_far.x - HALF_MAP, HORSE_Y);
            horse.set_camera(camera);
            sort_sprite(horse, false);
            bn::sprite_ptr reindeer_a = bn::sprite_items::world_reindeer.create_sprite(
                    world_reindeer[0].x - HALF_MAP, world_reindeer[0].y - HALF_MAP);
            bn::sprite_ptr reindeer_b = bn::sprite_items::world_reindeer.create_sprite(
                    world_reindeer[1].x - HALF_MAP, world_reindeer[1].y - HALF_MAP);

            reindeer_a.set_camera(camera);
            sort_sprite(reindeer_a, false);
            reindeer_a.set_z_order(1);      // the back one
            reindeer_b.set_camera(camera);
            sort_sprite(reindeer_b, false);

            // Footprints in the snow, and your reflection in the pond.
            bn::vector<footprint, FOOTPRINT_POOL> footprints;

            // The pony's hoofprints and Cheng's footprints (decision 0052), on fresh snow only, like yours.
            bn::vector<trail_print, TRAIL_POOL> trail_prints;

            auto leave_print = [&](int px, int py, int frame, bool mirrored = false) {
                if(! print_on_snow(px, py) || bn::sprites::available_items_count() < PRINT_SPARE_SPRITES)
                {
                    return;
                }

                if(trail_prints.full())
                {
                    trail_prints.erase(trail_prints.begin());
                }

                bn::sprite_ptr print = bn::sprite_items::world_prints.create_sprite(px, py, frame);
                print.set_horizontal_flip(mirrored);
                print.set_camera(camera);
                print.set_bg_priority(PRIORITY_BEHIND);
                print.set_z_order(2);
                trail_prints.push_back({ print, frame_count(), frame });
            };
            bn::blending::set_transparency_alpha(bn::fixed(0.55));
            // The reflection is you upside down, squashed a little (so it fits on more of the pond) and
            // see-through. It fades in and out with the blend alpha (it is the only blended sprite here).
            bn::sprite_ptr reflection = player_item.create_sprite(0, 0);
            bn::affine_mat_attributes reflection_attributes;
            reflection_attributes.set_vertical_flip(true);
            reflection_attributes.set_vertical_scale(bn::fixed(REFLECTION_HEIGHT) / 32);
            bn::sprite_affine_mat_ptr reflection_mat = bn::sprite_affine_mat_ptr::create(reflection_attributes);
            reflection.set_affine_mat(reflection_mat);
            reflection.set_camera(camera);
            reflection.set_blending_enabled(true);
            reflection.set_bg_priority(PRIORITY_BEHIND);
            reflection.set_z_order(2);
            reflection.set_visible(false);
            int reflection_level = 0;       // 0 (hidden) .. REFLECTION_FADE (fully shown)

            // The one spare effect sprite (hidden until needed): carrot and heart for the pony, hearts, Billy's fish for
            // Easton, Cheng's sneeze, and between those the sparkle on the tree (decision 0073: it had its own sprite).
            bn::sprite_ptr effect = bn::sprite_items::world_fx.create_sprite(0, 0);
            effect.set_camera(camera);
            effect.set_bg_priority(1);
            effect.set_z_order(-1);
            effect.set_visible(false);

            // Shows `frame` of world_fx on it, over everything (whatever it was showing is gone).
            auto take_effect = [&](int frame) {
                sparkle_on = false;
                effect.set_tiles(bn::sprite_items::world_fx.tiles_item(), frame);
                effect.set_bg_priority(1);
                effect.set_z_order(-1);
                effect.set_visible(true);
            };

            // The hidden presents not found yet (glinting now and then). In front of or behind the top layer
            // as tools/art/depth_audit.py worked out for each (a present is much shorter than a person), so the
            // ones hidden behind trees really are behind them.
            bn::optional<bn::sprite_ptr> presents[world_present_count];

            for(int i = 0; i < world_present_count; ++i)
            {
                if(! progress::present_found(i))
                {
                    bn::fixed x = world_x(world_present_spots[i].x);
                    bn::fixed y = world_y(world_present_spots[i].y);
                    bn::sprite_ptr sprite = bn::sprite_items::world_fx.create_sprite(x, y + 8, PRESENT_FRAME + i);
                    sprite.set_camera(camera);
                    sort_sprite(sprite, world_present_depth[i] & 1);    // (its own shape; sort_people() sorts it with people)
                    presents[i] = sprite;
                }
            }

            // The snowmen's outfits (a hat, scarf or earmuffs over the snowman on the top layer). Same BG priority
            // as the top layer (the sprite wins the tie) and z 2 (like the ornaments): a person in front of the
            // snowman is in front of the outfit, a person behind it is behind it.
            bn::optional<bn::sprite_ptr> outfits[world_snowman_count];

            auto dress_snowman = [&](int i) {
                int outfit = progress::snowman_outfit(i);

                if(outfit <= 0 || outfit >= progress::SNOWMAN_OUTFITS)
                {
                    outfits[i].reset();
                    return;
                }

                bn::fixed x = world_x(world_snowmen[i].x) + outfit_dx[outfit];
                bn::fixed y = world_snowmen[i].y * CELL - HALF_MAP + outfit_dy[outfit];

                if(outfits[i])
                {
                    outfits[i]->set_tiles(bn::sprite_items::world_fx.tiles_item(), 6 + outfit);
                    outfits[i]->set_position(x, y);
                }
                else
                {
                    bn::sprite_ptr sprite = bn::sprite_items::world_fx.create_sprite(x, y, 6 + outfit);
                    sprite.set_camera(camera);
                    sprite.set_bg_priority(TOP_LAYER_PRIORITY);
                    sprite.set_z_order(ORNAMENT_Z);
                    outfits[i] = sprite;
                }
            };

            for(int i = 0; i < world_snowman_count; ++i)
            {
                dress_snowman(i);
            }

            auto npc_at =[&npcs](int x, int y) -> npc* {
                for(npc& n : npcs)
                {
                    if(n.x == x && n.y == y)
                    {
                        return &n;
                    }
                }

                return nullptr;
            };

            // --- the living town (decision 0039): Cheng jogs round the Rec Hall (unless you're him). Like everyone who
            // moves, his cell (n.x, n.y) is taken from the start of a step, and the cell he's leaving until the step
            // ends (`jog.from_*`), so nobody walks into him. (The rest of the living town comes after the camera.)
            struct stroller
            {
                int from_x = -1, from_y = -1;       // the cell being left while a step is under way
                int move_left = 0;                  // pixels left in the step
                int dir = DIR_DOWN;
                int wait = 0;                       // frames waited for a cell to come free
                int cat_wait = 0;                   // ... for a cat with nowhere to go
                bool cat_ahead = false;             // there's one on his next cell (living_tick())
                int anim = 0;
            };

            npc* jogger = nullptr;
            bool town_live = false;     // scenes' idle(): may the town's movers start new steps? (yes while a snowball flies)
            npc* town_hold = nullptr;   // ... except this one (the snowball's target: it waits to be hit)
            stroller jog;

            for(npc& n : npcs)
            {
                if(n.character == chr::CHENG && n.spot < world_npc_spot_count)
                {
                    jogger = &n;
                }
            }

            // --- the town reacts to you (decision 0072): who or what you face right now, if A does something with it. The
            // state is here because the town's movers look at it; the rest is at react_tick(), after the A targets.
            enum class thing { NONE, DOORMAT, PONY, TREE, PERSON, CAT, PLAQUE, BENCH, SNOWMAN, HAY, PONY_HAY,
                               CARROTS, GRASS, REINDEER, DOOR, PRESENT };

            struct a_target
            {
                thing what = thing::NONE;
                int index = -1;             // the game, cat, snowman, reindeer, family door or present
                npc* who = nullptr;

                bool operator==(const a_target& other) const = default;
            };

            struct
            {
                a_target to;                // what reacted last (NONE once you turn or step away)
                int age = -1;               // frames since it reacted (-1: not yet, they're finishing a step)
                int lift = 0;               // how high the hop has them right now (pixels)
                bool looking = false;       // they're looking at you (they don't start a step or go on with their work)
                int glint = -1;             // the doormat glint sprite lent to a twinkle (-1: none)
                int glint_age = 0;
                int twinkles = 0, hops = 0; // (counted for the dev ROM's check)

                bool holds(const npc* n) const { return looking && n && to.who == n; }
                bool holds_animal(thing what, int index) const { return looking && to.what == what && to.index == index; }
            }
            react;

            // The pony's centre x (living town 3, decision 0051: it's ridden on open snow, see pony_tick()) and the cells
            // it stands on: 2 or 3 of the riding lane's row (it's 32 px wide). Nobody walks through those.
            bn::fixed pony_x = world_horse.x - HALF_MAP;    // (it starts resting at the west end, by Ella)

            auto pony_covers = [&](int x, int y) {
                int px = pony_x.integer() + HALF_MAP;
                return y == world_ride_lane_y && x >= (px - 15) / CELL && x <= (px + 15) / CELL;
            };

            auto blocked = [&](int x, int y) {
                return solid_tile(layout_at(x, y)) || npc_at(x, y) != nullptr || pony_covers(x, y) ||
                       (jog.move_left > 0 && jog.from_x == x && jog.from_y == y);
            };

            // After Change character the player can be on a spot someone now stands on (a guide or townsfolk
            // spot that was free while the old character stood there, e.g. Adam's spot after switching from
            // Adam). Step aside onto a free neighbouring cell: plain ground, not the ice, a doormat or a spot.
            // Or the pony does: it starts resting at the west end of its lane, wherever it was when the map closed.
            if(npc_at(g_cell_x, g_cell_y) || pony_covers(g_cell_x, g_cell_y))
            {
                constexpr int steps[4][2] = { { 0, 1 }, { -1, 0 }, { 1, 0 }, { 0, -1 } };

                for(const auto& step : steps)
                {
                    int x = g_cell_x + step[0];
                    int y = g_cell_y + step[1];
                    char c = layout_at(x, y);

                    if(! blocked(x, y) && c != '~' && c != 'N' && place_at(x, y) < 0)
                    {
                        g_cell_x = x;
                        g_cell_y = y;
                        player.set_position(world_x(x), world_y(y));
                        sort_sprite(player, is_behind_something(player.x(), player.y()));
                        break;
                    }
                }
            }

            snowfall snow(14, 1);
            label info_place, info_game, info_best, info_hint;
            int step_pace = 0, step_frames = 0, step_owed = 0;      // your step: speed, frames left, hundredths left over
            int shown_place = -2;
            int chimed_place = place_at(g_cell_x, g_cell_y);    // the doormat that has chimed (decision 0084): not again
                                                            // until you step off it, nor when you come out of a game

            int cell_x = g_cell_x;
            int cell_y = g_cell_y;
            int dir = g_dir;
            int move_left = 0;      // pixels left in the current step
            bool sliding = false;   // the current step is on (or onto, or off) the ice: no walk cycle, no turning
            int step_count = 0;
            int bump_cooldown = 0;
            bn::fixed pos_x = world_x(cell_x);
            bn::fixed pos_y = world_y(cell_y);
            bn::fixed cam_x = 0, cam_y = 0;

            auto place_camera = [&]() {
                bn::fixed old_x = cam_x, old_y = cam_y;
                cam_x = bn::clamp(pos_x, bn::fixed(-HALF_MAP + 120), bn::fixed(HALF_MAP - 120));
                cam_y = bn::clamp(pos_y + 8, bn::fixed(-HALF_MAP + 80), bn::fixed(HALF_MAP - 80));
                camera.set_position(cam_x, cam_y);
                return bn::fixed_point(cam_x - old_x, cam_y - old_y);
            };

            // --- the living town (decision 0039), the rest: a small system for people and animals who move on their own.
            //   - Movers step from cell to cell like the player, on whole pixels, so the depth table (depth_at()) sorts
            //     them against the houses and trees wherever they are, and sort_people() against everyone else.
            //   - They only start a new step in the walk loop (living_tick(true)). In a scene (idle()) they finish the
            //     step they're on and wait, so the paths a scene worked out stay right.
            //   - People who move stay in `npcs` (n.x, n.y = their cell), so talking to them, bumping into them, snowballs
            //     and the guides' paths treat them like anyone else. Animals (Lillian's cats) are in nobody's way.
            // Today: Cheng jogs his loop (world_jog_route), Cherry knits, Pepper and Begonia wander round Lillian (or
            // follow you around when you play as Lillian).

            // True when the player is on (x, y), or stepping into or out of it.
            auto player_on = [&](int x, int y) {
                int px = pos_x.integer() + HALF_MAP - CELL / 2;
                int py = pos_y.integer() + HALF_MAP;
                return (x == cell_x && y == cell_y) || (x >= px / CELL && x <= (px + CELL - 1) / CELL &&
                                                        y >= py / CELL && y <= (py + CELL - 1) / CELL);
            };

            // Cheng, on the cell `index` of his loop.
            auto put_jogger = [&](int index) {
                g_jog_index = index;
                jogger->x = world_jog_route[index].x;
                jogger->y = world_jog_route[index].y;
                jogger->sprite.set_position(world_x(jogger->x), world_y(jogger->y));
                sort_sprite(jogger->sprite, is_behind_something(jogger->sprite.x(), jogger->sprite.y()));
                jog = stroller();
            };

            if(jogger)
            {
                // Back where he was on his loop (or, the first time, on the cell of it nearest his spot), else the next
                // free cell on it: not yours, nobody else's.
                int start = g_jog_index;

                if(start < 0)
                {
                    int best = 1000;

                    for(int i = 0; i < world_jog_route_count; ++i)
                    {
                        int d = bn::abs(world_jog_route[i].x - jogger->x) + bn::abs(world_jog_route[i].y - jogger->y);

                        if(d < best)
                        {
                            best = d;
                            start = i;
                        }
                    }
                }

                for(int k = 0; k < world_jog_route_count; ++k)
                {
                    int i = (start + k) % world_jog_route_count;
                    int x = world_jog_route[i].x, y = world_jog_route[i].y;

                    if(! player_on(x, y) && ! npc_at(x, y))
                    {
                        put_jogger(i);
                        break;
                    }
                }

                SB_EV("living town: Cheng jogs from ", jogger->x, ",", jogger->y);
            }

            // Cheng's next stride. With `may_start`, a new step can begin: to the next cell of his loop if it's free.
            // You in the way: he jogs on the spot facing you for a moment, then turns and runs the loop the other way
            // (so he never traps you; make_world.py check_jog_route() makes sure no cell of the loop is the only way
            // anywhere).
            auto jog_tick = [&](bool may_start) {
                if(! jogger)
                {
                    return;
                }

                npc& n = *jogger;
                const bn::sprite_item& item = character_sprite(n.character);      // (with his hat: 0091)
                int view = jog.dir == DIR_DOWN ? 0 : jog.dir == DIR_UP ? 1 : 2;

                if(jog.move_left > 0)
                {
                    int speed = bn::min(JOG_SPEED, jog.move_left);
                    jog.move_left -= speed;
                    bn::fixed x = n.sprite.x() + (jog.dir == DIR_LEFT ? -speed : jog.dir == DIR_RIGHT ? speed : 0);
                    bn::fixed y = n.sprite.y() + (jog.dir == DIR_UP ? -speed : jog.dir == DIR_DOWN ? speed : 0);
                    n.sprite.set_position(x, y);
                    sort_sprite(n.sprite, is_behind_something(x, y));
                    n.sprite.set_tiles(item.tiles_item(),
                                       CHENG_RUN_FRAME + view * 2 + (jog.anim++ / JOG_STRIDE_FRAMES) % 2);
                    n.sprite.set_horizontal_flip(jog.dir == DIR_LEFT);

                    if(jog.move_left == 0)
                    {
                        jog.from_x = -1;
                        jog.from_y = -1;
                    }

                    return;
                }

                if(! may_start)
                {
                    return;
                }

                int ahead = (g_jog_index + g_jog_way + world_jog_route_count) % world_jog_route_count;
                int nx = world_jog_route[ahead].x, ny = world_jog_route[ahead].y;

                bool someone = player_on(nx, ny) || npc_at(nx, ny);

                if(someone || jog.cat_ahead)
                {
                    // Jogging on the spot, facing whoever's in the way. (A cat only when it's boxed in: they get out of
                    // his way in good time, cat_flees(). He doesn't turn round for one, unless it's stuck there.)
                    jog.dir = direction_towards(n.x, n.y, nx, ny);
                    view = jog.dir == DIR_DOWN ? 0 : jog.dir == DIR_UP ? 1 : 2;
                    n.sprite.set_tiles(item.tiles_item(), ((jog.wait + jog.cat_wait) / 8) % 2 ? CHENG_RUN_FRAME + view * 2 :
                                                          stand_frame(jog.dir));
                    n.sprite.set_horizontal_flip(jog.dir == DIR_LEFT);

                    if(someone ? ++jog.wait > JOG_PATIENCE : ++jog.cat_wait > CAT_PATIENCE)
                    {
                        g_jog_way = -g_jog_way;
                        jog.wait = 0;
                        jog.cat_wait = 0;
                        SB_EV("living town: Cheng turns round at ", n.x, ",", n.y);
                    }

                    return;
                }

                jog.wait = 0;
                jog.cat_wait = 0;

                {
                    // A footprint where he's leaving (one a cell, left and right in turn, like yours).
                    bool across = nx != n.x;
                    int side = (g_jog_index & 1) ? 3 : -3;
                    leave_print(world_x(n.x).right_shift_integer() + (across ? 0 : side),
                                world_y(n.y).right_shift_integer() + 10 + (across ? side : 0), across ? 1 : 0);
                }

                jog.from_x = n.x;
                jog.from_y = n.y;
                jog.dir = direction_towards(n.x, n.y, nx, ny);
                jog.move_left = CELL;
                n.x = nx;
                n.y = ny;
                g_jog_index = ahead;
            };

            // Someone who moves stops where they are for a talk (or a snowball): Cheng finishes his stride at once.
            auto settle = [&](npc& n) {
                if(&n == jogger && jog.move_left > 0)
                {
                    put_jogger(g_jog_index);
                }
            };

            // Who you talk to on (x, y): whoever's cell it is, or Cheng when he's mid-stride out of it (his sprite is
            // still mostly there): he steps back onto it, so the chat happens where you see him.
            auto npc_to_talk = [&](int x, int y) -> npc* {
                if(npc* n = npc_at(x, y))
                {
                    return n;
                }

                if(jogger && jog.move_left > 0 && jog.from_x == x && jog.from_y == y)
                {
                    put_jogger((g_jog_index - g_jog_way + world_jog_route_count) % world_jog_route_count);
                    return jogger;
                }

                return nullptr;
            };

            // Cherry knits while she stands (not while she talks: talking sets her frames, the next tick puts the
            // knitting back). 8 frames a stitch for 3 seconds, then a second's rest.
            npc* knitter = nullptr;

            for(npc& n : npcs)
            {
                if(n.character == chr::CHERRY && n.spot < world_npc_spot_count &&
                   spot_role(n.spot) != npc_role::IGLOO_FISHER)
                {
                    knitter = &n;
                }
            }

            int knit_shown = -1;
            bool knit_hold = false;     // she's walking up to you with the skis (decision 0065): no knitting

            auto knit_tick = [&]() {
                if(! knitter || knit_hold)
                {
                    return;
                }

                int t = frame_count() % 240;
                int f = CHERRY_KNIT_FRAME + (t < 180 ? (t / 8) % 4 : 0);

                if(f != knit_shown || knitter->sprite.horizontal_flip())
                {
                    knit_shown = f;
                    knitter->sprite.set_tiles(bn::sprite_items::chr_cherry.tiles_item(), f);
                    knitter->sprite.set_horizontal_flip(false);
                }
            };

            // Lillian's cats, Pepper and Begonia (world_cats): they wander round her (within world_cat_home_radius
            // cells), sit, groom and nap, and follow you when you're Lillian. They're in nobody's way: they never block
            // a cell, and if anyone walks onto one it hops aside (in a scene too: make_way()). Their sprites are 16x16 with the feet on the bottom of the
            // cell, so a cat's centre is 8 px below a person's on the same cell.
            struct cat_state
            {
                bn::sprite_ptr sprite;
                int x, y;               // the cell it's on (or stepping into)
                int move_left = 0;
                int dir = DIR_RIGHT;
                bool left = false;      // facing left
                int pose = CAT_SIT;
                int timer = 0;          // frames until it does something else
                int shown = -1;         // the frame it shows
                int goal_x = -1;        // a stroll's end (it walks all the way there, then sits); -1: none
                int goal_y = -1;
                int butt_x = 0;         // Easton headbutting: the way to who he bumps (-1, 0 or 1)
                int butt_y = 0;
            };

            bn::vector<cat_state, CAT_COUNT> cats;
            int easton = -1;            // which of them is Easton (decision 0073; he's put down after Lillian's)
            npc* easton_owner = nullptr;                                // Aiden (nullptr when you're him) ...
            bool easton_follows = player_character() == chr::AIDEN;     // ... then he follows you
            enum class easton_job { NONE, GREET, BUMP, EAT } easton_does = easton_job::NONE;    // what he's on his way to
            int easton_wait = 0;        // frames before he looks again whether Adam or Charly is near
            int heart_age = -1;         // the heart over him while you walk about (the `effect` sprite, lent): -1 none
            bn::fixed_point heart_at;
            npc* cat_owner = nullptr;   // Lillian (nullptr when you're her: then they follow you)
            bool cats_follow = player_character() == chr::LILLIAN;
            // You're Billy: they sit by the fishing hole with Lillian and stare at it (decision 0075).
            const bool cats_fish = npc_role_stood_in(npc_role::IGLOO_FISHER, player_character());

            // Where a cat goes to get out of a scene's way (make_way()), step by step.
            constexpr int WAY_MAX = 14;
            struct { signed char x[WAY_MAX], y[WAY_MAX]; int length = 0, step = 0; } cat_way[CAT_COUNT];

            // Cells a cat keeps off in normal play (decision 0075): where Cheng and the ridden pony are and will soon be, and
            // the cells right above (their heads pass over those). A bit per cell; keep_clear() fills it every frame.
            unsigned mover_rows[world_rows] = {};

            auto mover_coming = [&](int x, int y) {
                return y >= 0 && y < world_rows && x >= 0 && x < world_columns && (mover_rows[y] >> x & 1);
            };

            // Where a cat was when it got out of their way, and what it was doing: it goes back to that.
            struct { int x = -1, y = -1, pose = 0, timer = 0, you_x = 0, you_y = 0, wait = 0; } cat_back[CAT_COUNT];
            int cat_rest[CAT_COUNT] = {};   // frames before a cat that found no way looks again (finding one costs time)
            int trail_x[6], trail_y[6]; // your last cells, newest first (the cats follow in your footsteps)

            for(npc& n : npcs)
            {
                if(n.character == chr::LILLIAN)
                {
                    cat_owner = &n;
                }

                if(n.character == chr::AIDEN)
                {
                    easton_owner = &n;
                }
            }

            // Easton's on his way to you, or headbutting someone: he doesn't stop to look at you (decision 0072's reactions).
            auto easton_busy = [&](int i) {
                return i == easton && (easton_does == easton_job::GREET || cats[i].butt_x || cats[i].butt_y);
            };

            auto cat_base = [&](int i) { return i == easton ? 0 : i * CAT_FRAMES; };

            // Shows a frame of the cat's own sheet.
            auto set_cat_frame = [&](int i, int frame) {
                cats[i].sprite.set_tiles(i == easton ? bn::sprite_items::world_easton.tiles_item() :
                                                       bn::sprite_items::world_cats.tiles_item(), frame);
            };

            SB_DEV_ONLY(auto cat_name = [&](int i) { return cat_names[i == easton ? LILLIANS_CATS : i]; };)

            // Begonia `t` frames into her butt pats: up comes the butt, a pat every 28 frames (Lillian's hand is down while
            // (t / 14) % 2), and a wiggle the other way in between.
            auto butt_pose = [&](int t) { return BUTT_UP + ((t / 14) % 2 ? 2 : (t / 28) % 2); };

            // The frame a cat's pose shows now (Easton waves his paws when he's flopped over, and chews).
            auto cat_pose_frame = [&](int i) {
                int pose = cats[i].pose;

                if(cats_fish && i != easton && pose == CAT_SIT && cats[i].x == cat_fishing_spots[i].x &&
                   cats[i].y == cat_fishing_spots[i].y)
                {
                    return CAT_HOLE_FRAME + i;      // staring at the fishing hole
                }

                if(i != easton && pose >= BUTT_UP)
                {
                    return BUTT_UP_FRAME + pose - BUTT_UP;
                }

                int step = i != easton ? 0 : pose == EASTON_FLOP ? (frame_count() / 24) % 2 :
                           pose == EASTON_NIBBLE ? (frame_count() / 10) % 2 : 0;
                return cat_base(i) + pose + step;
            };

            // Easton's patch of snow by the Wang house, and the bit round Aiden where he goes to bump him.
            auto easton_patch = [&](int x, int y) {
                const world_rect& r = world_easton_patch;
                return x >= r.x0 && x <= r.x1 && y >= r.y0 && y <= r.y1;
            };

            // ... where he stays: not right above the snowman or Aiden, who would hide him, and not right by the Stable's wall
            // (he's a bit wider than a cell).
            auto easton_rests = [&](int x, int y) {
                return easton_patch(x, y) && ! solid_tile(layout_at(x, y + 1)) && ! npc_at(x, y + 1) &&
                       (! solid_tile(layout_at(x + 1, y)) || x + 1 == world_easton_grass.x);
            };

            auto easton_home = [&](int x, int y) {
                const world_rect& r = world_easton_patch;
                return x >= r.x0 && x <= r.x1 + 1 && y >= r.y0 && y <= r.y1 + 2;
            };

            for(int i = 0; i < 6; ++i)
            {
                trail_x[i] = cell_x;
                trail_y[i] = cell_y;
            }

            // The pony's cells, and the one it's about to step onto.
            auto pony_near = [&](int x, int y) {
                int px = pony_x.integer() + HALF_MAP;
                return y == world_ride_lane_y && x >= (px - 23) / CELL && x <= (px + 23) / CELL;
            };

            // Is someone on (x, y), or stepping onto it? Then no cat stays there.
            auto someone_on = [&](int x, int y) {
                return (x == cell_x && y == cell_y) || npc_at(x, y) || pony_near(x, y);
            };

            auto cat_at = [&](int x, int y) {
                for(int i = 0; i < cats.size(); ++i)
                {
                    if(cats[i].x == x && cats[i].y == y)
                    {
                        return i;
                    }
                }

                return -1;
            };

            // Where a cat fits: snow or path (no ice, doormat, present or anyone's cell), not another cat's cell.
            auto cat_fits = [&](int x, int y, int me, bool past_cats = false) {
                char c = layout_at(x, y);

                if(solid_tile(c) || c == '~' || place_at(x, y) >= 0 || npc_at(x, y) || pony_near(x, y))
                {
                    return false;
                }

                if(x == world_igloo_x && y == world_igloo_y + world_igloo_h + 1)
                {
                    return false;       // (the one cell of shore below that, shut in by a rock, the trees and the ice: the same)
                }

                if(y == world_igloo_y + world_igloo_h && x >= world_igloo_x && x < world_igloo_x + world_igloo_w)
                {
                    return false;       // (v0.6.1 round 2: the bit of shore under the igloo is shut in by the igloo,
                                        // a rock, the cooler and the ice: a cat put there could never get out)
                }

                for(int i = 0; i < world_present_count; ++i)
                {
                    if(presents[i] && world_present_spots[i].x == x && world_present_spots[i].y == y)
                    {
                        return false;
                    }
                }

                int other = cat_at(x, y);

                return other < 0 || other == me || past_cats;
            };

            // Where a cat may go: where it fits, and (when it isn't following you) close to home: round Lillian, or for
            // Easton his patch. One that's further out (it followed Cheng a step, or ran to greet you) may walk back.
            auto cat_can_walk = [&](int x, int y, int me) {
                if(! cat_fits(x, y, me) || mover_coming(x, y))
                {
                    return false;
                }

                if(me >= 0 && me == easton)
                {
                    return easton_follows || easton_does == easton_job::GREET || easton_home(x, y) ||
                           ! easton_home(cats[me].x, cats[me].y);
                }

                if(cats_fish)
                {
                    const world_cell& home = cat_fishing_spots[0];
                    int now = me < 0 ? 0 : bn::abs(cats[me].x - home.x) + bn::abs(cats[me].y - home.y);
                    return bn::abs(x - home.x) + bn::abs(y - home.y) <= bn::max(2, now);
                }

                if(! cats_follow && cat_owner)
                {
                    int now = me < 0 ? 0 : bn::abs(cats[me].x - cat_owner->x) + bn::abs(cats[me].y - cat_owner->y);
                    return bn::abs(x - cat_owner->x) + bn::abs(y - cat_owner->y) <= bn::max(world_cat_home_radius, now);
                }

                return true;
            };

            auto place_cat_sprite = [&](cat_state& cat, bn::fixed x, bn::fixed y) {
                cat.sprite.set_position(x, y);
                sort_sprite(cat.sprite, is_behind_something(x, y - 8));     // (as a person standing there would be)
            };

            if(cats_follow || cat_owner)
            {
                int hx = cats_follow ? cell_x : cat_owner->x;
                int hy = cats_follow ? cell_y : cat_owner->y;
                // Spots round home, nearest first: beside, then a little further.
                constexpr int offsets[12][2] = { { -1, 0 }, { 1, 0 }, { -1, 1 }, { 1, 1 }, { 0, 1 }, { -2, 0 },
                                                 { 2, 0 }, { -1, -1 }, { 1, -1 }, { 0, -1 }, { 0, 2 }, { -2, 1 } };

                for(int i = 0; i < LILLIANS_CATS; ++i)
                {
                    for(const auto& o : offsets)
                    {
                        int x = (cats_fish ? cat_fishing_spots[i].x + 1 : hx) + o[0];
                        int y = (cats_fish ? cat_fishing_spots[i].y : hy) + o[1];

                        if(cat_can_walk(x, y, -1) && ! player_on(x, y))
                        {
                            bn::sprite_ptr sprite = bn::sprite_items::world_cats.create_sprite(world_x(x), world_y(y) + 8,
                                                                                            i * CAT_FRAMES);
                            sprite.set_camera(camera);
                            cats.push_back({ sprite, x, y });
                            cats.back().left = cats_fish || o[0] > 0;
                            cats.back().timer = rand_range(30, 150);
                            place_cat_sprite(cats.back(), sprite.x(), sprite.y());
                            break;
                        }
                    }
                }

                SB_EV("living town: ", cats.size(), " cats ", cats_follow ? "follow you" : cats_fish ? "by the fishing hole" : "by Lillian");
            }

            // Easton: beside you when you're Aiden, else on his patch (the middle first).
            {
                constexpr int beside[12][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 1, 1 }, { -1, 1 }, { 2, 0 }, { -2, 0 },
                                                { 0, -1 }, { 1, -1 }, { -1, -1 }, { 0, 2 }, { 0, -2 } };
                int hx = easton_follows ? cell_x : world_easton_patch.x0 + 1;
                int hy = easton_follows ? cell_y : world_easton_patch.y0 + 1;

                for(int k = easton_follows ? 0 : -1; k < 12; ++k)
                {
                    int x = hx + (k < 0 ? 0 : beside[k][0]), y = hy + (k < 0 ? 0 : beside[k][1]);

                    if(cat_fits(x, y, -1) && ! player_on(x, y) && (easton_follows || easton_patch(x, y)))
                    {
                        easton = cats.size();
                        bn::sprite_ptr sprite = bn::sprite_items::world_easton.create_sprite(world_x(x), world_y(y) + 8);
                        sprite.set_camera(camera);
                        cats.push_back({ sprite, x, y });
                        cats.back().timer = rand_range(60, 120);
                        place_cat_sprite(cats.back(), sprite.x(), sprite.y());
                        SB_EV("easton: at ", x, ",", y, easton_follows ? " with you" : " at home");
                        break;
                    }
                }
            }

            // The heart over Easton while you walk about: the pony's `effect` sprite, lent (so it costs none). Anything
            // else that uses it takes it over: it's only hidden while it's still where this put it.
            auto end_heart = [&]() {
                if(heart_age >= 0)
                {
                    heart_age = -1;

                    if(effect.position() == heart_at)
                    {
                        effect.set_visible(false);
                    }
                }
            };

            auto start_heart = [&](const cat_state& cat, int lift) {
                if(sparkle_on || ! effect.visible())
                {
                    heart_age = 0;
                    heart_at = bn::fixed_point(cat.sprite.x(), cat.sprite.y() - lift);
                    take_effect(1);
                    effect.set_position(heart_at);
                }
            };

            auto heart_tick = [&](bool walking) {
                if(heart_age < 0)
                {
                    return;
                }

                if(! walking || ++heart_age > 45 || ! (effect.position() == heart_at))
                {
                    end_heart();
                }
                else if(heart_age % 3 == 0)
                {
                    heart_at.set_y(heart_at.y() - 1);
                    effect.set_position(heart_at);
                }
            };

            // Easton starts a headbutt (a few nudges) at whoever is on (x, y), beside him.
            auto easton_butts = [&](cat_state& cat, int x, int y) {
                cat.pose = EASTON_BUTT;
                cat.timer = 64;
                cat.butt_x = x - cat.x;
                cat.butt_y = y - cat.y;
                cat.left = cat.butt_x < 0 || (cat.butt_x == 0 && cat.left);
                start_heart(cat, cat.butt_y < 0 ? 44 : 16);     // (over the head of someone above him)
            };

            // Does Easton run to you now? Adam and Charly, the first time they come near since power-on.
            auto easton_greets = [&](cat_state& cat) {
                int me = player_character();
                int away = bn::abs(cat.x - cell_x) + bn::abs(cat.y - cell_y);

                if((me != chr::ADAM && me != chr::CHARLY) || (g_easton_greeted & (1 << me)) || scripted || town_live ||
                   away > EASTON_GREET_CELLS + (easton_does == easton_job::GREET ? 4 : 0))
                {
                    return false;
                }

                return easton_wait == 0;
            };

            // The free cell beside you he runs to (the nearest to him). False: there's none he can get to.
            auto easton_greet_cell = [&](const cat_state& cat, int& tx, int& ty) {
                constexpr int steps[4][2] = { { -1, 0 }, { 1, 0 }, { 0, 1 }, { 0, -1 } };
                int best = 1000;

                for(const auto& st : steps)
                {
                    int x = cell_x + st[0], y = cell_y + st[1];
                    int d = bn::abs(x - cat.x) + bn::abs(y - cat.y);

                    if(d < best && cat_fits(x, y, easton) && ! mover_coming(x, y) && ! player_on(x, y))
                    {
                        best = d;
                        tx = x;
                        ty = y;
                    }
                }

                return best < 1000;
            };

            // Easton stands still and his pose ran out (or you came near): what now? Sets (tx, ty) if he walks somewhere.
            auto easton_next = [&](cat_state& cat, int& tx, int& ty) {
                int roll = rand_range(0, 99);

#ifdef SBT_MAP_EASTON_POSE
                cat.pose = SBT_MAP_EASTON_POSE;     // (test switch: he just does this, all the time)
                cat.timer = 600;
                return;
#endif

                if(easton_follows)
                {
                    // With you, and you're standing about: bumps you now and then, flops, stares at nothing, naps.
                    cat.timer = rand_range(150, 300);

                    if(roll < 30 && bn::abs(cat.x - cell_x) + bn::abs(cat.y - cell_y) == 1)
                    {
                        easton_butts(cat, cell_x, cell_y);
                        SB_EV("easton: bumps you");
                    }
                    else
                    {
                        cat.pose = roll < 50 ? EASTON_FLOP : roll < 70 ? EASTON_STARE : roll < 85 ? CAT_SLEEP : CAT_SIT;
                    }

                    return;
                }

                const world_rect& r = world_easton_patch;
                cat.timer = rand_range(180, 360);

                if(! easton_rests(cat.x, cat.y) || roll < 12)       // home again, or a little stroll on his patch
                {
                    for(int k = 0; k < 12 && (tx < 0 || ! easton_rests(tx, ty) || ! cat_fits(tx, ty, easton)); ++k)
                    {
                        tx = rand_range(r.x0, r.x1);
                        ty = rand_range(r.y0, r.y1);
                    }

                    cat.timer = rand_range(30, 90);
                }
                else if(roll < 40)
                {
                    easton_does = easton_job::EAT;
                    tx = world_easton_grass.x - 1;
                    ty = world_easton_grass.y;
                }
                else if(roll < 52)
                {
                    // Down to Aiden: from the cell in front of him (above him, Aiden would hide him).
                    if(easton_owner && cat_can_walk(easton_owner->x, easton_owner->y + 1, easton))
                    {
                        easton_does = easton_job::BUMP;
                        tx = easton_owner->x;
                        ty = easton_owner->y + 1;
                    }
                }
                else
                {
                    cat.pose = roll < 74 ? EASTON_FLOP : roll < 85 ? EASTON_STARE : roll < 95 ? CAT_SLEEP : CAT_PURR;
                    cat.left = rand_range(0, 1);
                    cat.timer += cat.pose == CAT_SLEEP || cat.pose == EASTON_FLOP ? 300 : 0;
                    SB_EV("easton: pose ", cat.pose);
                }
            };

            // Easton got where he was going.
            auto easton_arrives = [&](cat_state& cat) {
                if(easton_does == easton_job::EAT && cat.x == world_easton_grass.x - 1 && cat.y == world_easton_grass.y)
                {
                    cat.pose = EASTON_NIBBLE;
                    cat.left = false;
                    cat.timer = rand_range(200, 360);
                    SB_EV("easton: eats his grass");
                }
                else if(easton_does == easton_job::BUMP && easton_owner && cat.x == easton_owner->x &&
                        cat.y == easton_owner->y + 1)
                {
                    easton_butts(cat, easton_owner->x, easton_owner->y);
                    SB_EV("easton: bumps Aiden");
                }

                easton_does = easton_job::NONE;
            };

            // A cat steps onto the cell (x, y) beside it.
            auto cat_steps = [&](cat_state& cat, int x, int y, bool hurry) {
                cat.dir = direction_towards(cat.x, cat.y, x, y);
                cat.left = cat.dir == DIR_LEFT ? true : cat.dir == DIR_RIGHT ? false : cat.left;
                cat.x = x;
                cat.y = y;
                cat.move_left = CELL;
                cat.timer = hurry ? -1 : cat.timer;
                cat.butt_x = 0;
                cat.butt_y = 0;
            };

            // The cells Cheng and the pony need now and soon (mover_rows). Cheng: where he is and JOG_LOOK cells ahead; with
            // you or someone in his way he'll turn round, so then the cells behind him too. The pony: its whole short lane
            // while it's ridden, else just where it stands.
            auto keep_clear = [&]() {
                for(unsigned& row : mover_rows)
                {
                    row = 0;
                }

                auto mark = [&](int x, int y, int heads) {
                    for(int k = 0; k <= heads; ++k)
                    {
                        mover_rows[y - k] |= 1u << x;
                    }
                };

                bool ridden = player_character() != chr::ALYSSA;
                int lane_end = (ridden ? world_horse_far.x : world_horse.x) + 15;

                for(int x = (world_horse.x - 16) / CELL; x <= lane_end / CELL; ++x)
                {
                    mark(x, world_ride_lane_y, ridden ? 2 : 1);     // (the rider's hat is a row higher)
                }

                if(jogger)
                {
                    mark(jogger->x, jogger->y, 1);

                    if(jog.move_left > 0 && jog.from_x >= 0)
                    {
                        mark(jog.from_x, jog.from_y, 1);
                    }

                    int way = g_jog_way;

                    for(int k = 1, at = g_jog_index; k <= JOG_LOOK; ++k)
                    {
                        at = (at + way + world_jog_route_count) % world_jog_route_count;
                        const world_cell& c = world_jog_route[at];

                        if(player_on(c.x, c.y) || npc_at(c.x, c.y))
                        {
                            if(way != g_jog_way)
                            {
                                break;
                            }

                            way = -way;
                            at = g_jog_index;
                            k = 0;
                            continue;
                        }

                        mark(c.x, c.y, 1);
                    }
                }
            };

            // Is a cat on the cell (x, y), or still leaving it?
            auto cat_in_way = [&](int x, int y) {
                for(const cat_state& cat : cats)
                {
                    if((cat.x == x && cat.y == y) ||
                       (cat.move_left > CELL / 4 && bn::abs(cat.sprite.x() - world_x(x)) < CELL / 2 + 4 &&
                        bn::abs(cat.sprite.y() - 8 - world_y(y)) < CELL / 2 + 4))
                    {
                        return true;
                    }
                }

                return false;
            };

            // Cheng or the pony is coming: the cat trots to the nearest cell they don't need (cat_way, step by step), past
            // another cat if it has to, never past you or them. False: it's boxed in (then they wait for it).
            auto cat_flees = [&](int i) {
                constexpr int REACH = 6, SIDE = REACH * 2 + 1;
                constexpr int steps[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                cat_state& cat = cats[i];
                signed char from[SIDE * SIDE];      // the step (0-3) that reached each cell round it; -1: not reached
                unsigned char queue[SIDE * SIDE];
                int head = 0, tail = 0, goal = -1, spare = -1;

                for(signed char& f : from)
                {
                    f = -1;
                }

                constexpr int START = REACH * SIDE + REACH;
                from[START] = 4;
                queue[tail++] = START;

                while(head < tail && goal < 0)
                {
                    int at = queue[head++];

                    for(int k = 0; k < 4 && goal < 0; ++k)
                    {
                        int cx = at % SIDE + steps[k][0], cy = at / SIDE + steps[k][1];
                        int to = cy * SIDE + cx;

                        if(cx < 0 || cx >= SIDE || cy < 0 || cy >= SIDE || from[to] >= 0)
                        {
                            continue;
                        }

                        int x = cat.x + cx - REACH, y = cat.y + cy - REACH;

                        if(x < 0 || x >= world_columns || y < 0 || y >= world_rows || ! cat_fits(x, y, i, true) ||
                           player_on(x, y) || (jog.move_left > 0 && x == jog.from_x && y == jog.from_y))
                        {
                            continue;
                        }

                        from[to] = k;
                        queue[tail++] = to;
                        bool taken = mover_coming(x, y) || cat_at(x, y) >= 0;

                        for(int other = 0; other < cats.size(); ++other)
                        {
                            const auto& way = cat_way[other];
                            taken = taken || (other != i && way.step < way.length && way.x[way.length - 1] == x &&
                                              way.y[way.length - 1] == y);
                        }

                        if(! taken)
                        {
                            // (right behind someone's back only if there's nowhere else)
                            bool hidden = npc_at(x, y + 1) || player_on(x, y + 1);
                            (hidden ? spare : goal) = to;
                        }
                    }
                }

                goal = goal >= 0 ? goal : spare;
                auto& way = cat_way[i];
                way.length = 0;
                way.step = 0;

                if(goal < 0)
                {
                    return false;
                }

                int length = 0;

                for(int at = goal; at != START; at -= steps[from[at]][1] * SIDE + steps[from[at]][0])
                {
                    ++length;
                }

                if(length > WAY_MAX)
                {
                    return false;
                }

                way.length = length;

                for(int at = goal, k = length - 1; k >= 0; --k)
                {
                    way.x[k] = cat.x + at % SIDE - REACH;
                    way.y[k] = cat.y + at / SIDE - REACH;
                    at -= steps[from[at]][1] * SIDE + steps[from[at]][0];
                }

                return true;
            };

            auto cat_tick = [&](bool may_start) {
                // Your footsteps (for the cats to follow).
                if(cell_x != trail_x[0] || cell_y != trail_y[0])
                {
                    for(int i = 5; i > 0; --i)
                    {
                        trail_x[i] = trail_x[i - 1];
                        trail_y[i] = trail_y[i - 1];
                    }

                    trail_x[0] = cell_x;
                    trail_y[0] = cell_y;
                }

                heart_tick(may_start && ! town_live);

                if(easton_wait > 0)
                {
                    --easton_wait;
                }

                for(int i = 0; i < cats.size(); ++i)
                {
                    cat_state& cat = cats[i];
                    int frame = cat_pose_frame(i);
                    bool follows = i == easton ? easton_follows : cats_follow;

                    if(cat.move_left > 0 && someone_on(cat.x, cat.y))
                    {
                        // Someone steps onto the cell it's walking to: back it goes (unless someone's there too), and so
                        // does a cat right behind it.
                        auto turns_back = [&](cat_state& c, bool go) {
                            int x = c.x + (c.dir == DIR_LEFT ? 1 : c.dir == DIR_RIGHT ? -1 : 0);
                            int y = c.y + (c.dir == DIR_UP ? 1 : c.dir == DIR_DOWN ? -1 : 0);

                            if(c.move_left <= 0 || someone_on(x, y) || (! go && cat_at(x, y) >= 0))
                            {
                                return false;
                            }

                            if(go)
                            {
                                int left = CELL - c.move_left;
                                cat_steps(c, x, y, true);
                                c.move_left = left;
                                c.goal_x = -1;
                            }

                            return true;
                        };

                        int behind = cat_at(cat.x + (cat.dir == DIR_LEFT ? 1 : cat.dir == DIR_RIGHT ? -1 : 0),
                                            cat.y + (cat.dir == DIR_UP ? 1 : cat.dir == DIR_DOWN ? -1 : 0));

                        if(behind < 0 || turns_back(cats[behind], false))
                        {
                            if(turns_back(cat, true) && behind >= 0)
                            {
                                turns_back(cats[behind], true);
                            }
                        }
                    }

                    bool coming = may_start && mover_coming(cat.x, cat.y);
                    cat_rest[i] -= cat_rest[i] > 0;

                    if(coming && cat.move_left > 0)
                    {
                        cat.timer = -1;     // (no strolling there: hurry)
                        cat.goal_x = -1;
                    }
                    else if(coming && cat_rest[i] == 0 && (cat_way[i].step >= cat_way[i].length ||
                                                           mover_coming(cat_way[i].x[cat_way[i].length - 1],
                                                                        cat_way[i].y[cat_way[i].length - 1])))
                    {
                        auto& back = cat_back[i];

                        if(back.x < 0 && cat_way[i].step >= cat_way[i].length)
                        {
                            back = { cat.x, cat.y, cat.pose == EASTON_BUTT ? CAT_SIT : cat.pose, bn::max(cat.timer, 60),
                                     cell_x, cell_y, 0 };
                        }

                        place_cat_sprite(cat, world_x(cat.x), world_y(cat.y) + 8);

                        if(cat_flees(i))
                        {
                            SB_EV("out of the way: ", cat_name(i), " ", cat.x, ",", cat.y);
                            cat.goal_x = -1;
                            cat.pose = CAT_SIT;

                            if(i == easton)
                            {
                                easton_does = easton_job::NONE;
                            }
                        }
                        else
                        {
                            cat_rest[i] = 8;
                        }
                    }

                    if(cat.move_left > 0)
                    {
                        // Decision 0079: a lazy stroll (a pixel every other frame), walking along with you or out of
                        // someone's way (1 a frame, so they set off early: JOG_LOOK), and 2 only to keep up or in a hurry.
                        bool runs = i == easton && easton_does == easton_job::GREET;
                        int far = follows ? bn::abs(cat.x - cell_x) + bn::abs(cat.y - cell_y) : 0;
                        bool dash = far > 4 || runs || ((follows || cat.timer < 0) && bn::keypad::b_held()) ||  // (you're running)
                                    (! may_start && cat_way[i].length) ||       // (a scene is waiting for it)
                                    (cat.timer < 0 && jogger &&                 // (Cheng is right there)
                                     bn::abs(cat.sprite.x() - jogger->sprite.x()) < CELL * 2 &&
                                     bn::abs(cat.sprite.y() - 8 - jogger->sprite.y()) < CELL * 2) ||
                                    someone_on(cat.x, cat.y);       // (and it couldn't turn back: out from under them)
                        // (Decision 0085: following you is at your walking speed, 1.5, and 3 when you run far ahead.)
                        int pace = far > 6 && bn::keypad::b_held() ? 3 : dash ? 2 : follows ? 1 + frame_count() % 2 :
                                   cat.timer < 0 ? 1 : frame_count() % 2;
                        int speed = bn::min(pace, cat.move_left);
                        cat.move_left -= speed;
                        bn::fixed x = cat.sprite.x() + (cat.dir == DIR_LEFT ? -speed : cat.dir == DIR_RIGHT ? speed : 0);
                        bn::fixed y = cat.sprite.y() + (cat.dir == DIR_UP ? -speed : cat.dir == DIR_DOWN ? speed : 0);
                        place_cat_sprite(cat, x, y);
                        frame = cat_base(i) + CAT_WALK + (bn::abs(x.integer() + y.integer()) / CAT_STRIDE) % 2;

                        if(cat.move_left == 0)
                        {
                            if(cat.timer < 0)
                            {
                                cat.timer = rand_range(20, 60);
                            }

                            cat.pose = CAT_SIT;
                        }
                    }
                    else if(cat_way[i].step < cat_way[i].length)
                    {
                        // Out of a scene's way (make_way()).
                        int x = cat_way[i].x[cat_way[i].step], y = cat_way[i].y[cat_way[i].step];

                        if(! someone_on(x, y) && (cat_at(x, y) < 0 || cat_way[i].step < cat_way[i].length - 1))
                        {
                            ++cat_way[i].step;
                            cat_steps(cat, x, y, true);
                            frame = cat_base(i) + CAT_WALK;
                        }
                        else if(may_start)
                        {
                            cat_way[i].length = 0;      // (someone's there now: think again)
                        }
                    }
                    else if(may_start && (! react.holds_animal(thing::CAT, i) || easton_busy(i) || someone_on(cat.x, cat.y)))
                    {
                        int tx = -1, ty = -1;
                        bool hurry = false;
                        bool dodges = false;        // (hopping out from under someone)

                        if(cat.butt_x || cat.butt_y)
                        {
                            place_cat_sprite(cat, world_x(cat.x), world_y(cat.y) + 8);      // (off his last nudge)
                        }

                        if(player_on(cat.x, cat.y) || someone_on(cat.x, cat.y) || cat_at(cat.x, cat.y) < i)
                        {
                            // You (or someone else, the pony, or a cat with nowhere else to go) walked onto it: it hops
                            // aside, to the free cell beside it furthest from you (near its home if it can, and in a
                            // dead end right past you).
                            constexpr int steps[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                            int best = -1;

                            for(int k = 0; k < 12 && (k % 4 || best < 0); ++k)
                            {
                                // (k < 8: not in front of Cheng or the pony either)
                                int x = cat.x + steps[k % 4][0], y = cat.y + steps[k % 4][1];
                                int d = bn::abs(x - cell_x) + bn::abs(y - cell_y);

                                if((k < 4 ? cat_can_walk(x, y, i) : cat_fits(x, y, i, k >= 8)) &&
                                   (k < 8 ? ! player_on(x, y) && ! mover_coming(x, y) : ! someone_on(x, y)) && d > best)
                                {
                                    best = d;
                                    tx = x;
                                    ty = y;
                                }
                            }

                            hurry = true;
                            dodges = true;
                            cat_back[i].x = -1;
                        }
                        else if(i == easton && easton_greets(cat))
                        {
                            // Adam or Charly! He runs to you and headbutts you, once (you can walk right on).
                            int me = player_character();

                            if(bn::abs(cat.x - cell_x) + bn::abs(cat.y - cell_y) == 1)
                            {
                                g_easton_greeted |= 1 << me;
                                easton_does = easton_job::NONE;
                                easton_butts(cat, cell_x, cell_y);
                                sfx(bn::sound_items::sfx_confirm);
                                SB_EV("easton: greets ", character_name(me));
                            }
                            else if(easton_greet_cell(cat, tx, ty))
                            {
                                easton_does = easton_job::GREET;
                                hurry = true;
                            }
                            else
                            {
                                easton_wait = 60;
                            }
                        }
                        else if(cat_back[i].x >= 0 && ! (follows && (cell_x != cat_back[i].you_x || cell_y != cat_back[i].you_y)) &&
                                ++cat_back[i].wait < 900)
                        {
                            // It got out of Cheng's or the pony's way: they've passed, so back to where it was and what it
                            // was doing (unless you walked on and it follows you).
                            auto& back = cat_back[i];

                            if(cat.x == back.x && cat.y == back.y)
                            {
                                cat.pose = back.pose;
                                cat.timer = back.timer;
                                back.x = -1;
                            }
                            else if(back.wait % 8 == 0)
                            {
                                tx = back.x;
                                ty = back.y;
                            }
                        }
                        else if(follows)
                        {
                            cat_back[i].x = -1;

                            // A few steps behind you (the second cat further back), along your footsteps.
                            int behind = i == easton ? 0 : i;
                            int k = behind == 0 ? 1 : 3;

                            if(bn::abs(cat.x - trail_x[k]) + bn::abs(cat.y - trail_y[k]) > 0 &&
                               bn::abs(cat.x - cell_x) + bn::abs(cat.y - cell_y) > 1 + behind)
                            {
                                tx = trail_x[k];
                                ty = trail_y[k];
                            }
                            else if(i == easton && --cat.timer <= 0)
                            {
                                easton_next(cat, tx, ty);
                            }
                        }
                        else if(cat.goal_x >= 0)
                        {
                            // On a stroll: the next step towards its end (it was flipping poses more than walking).
                            tx = cat.goal_x;
                            ty = cat.goal_y;
                            cat.goal_x = -1;    // (set again below while there's still a way on)
                        }
                        else if(i == easton)
                        {
                            if(easton_does == easton_job::GREET)
                            {
                                easton_does = easton_job::NONE;     // (you went off: never mind, home again)
                            }

                            if(easton_does != easton_job::NONE)
                            {
                                easton_arrives(cat);
                            }
                            else if(--cat.timer <= 0)
                            {
                                easton_next(cat, tx, ty);
                            }
                        }
                        else if(cats_fish)
                        {
                            // By the fishing hole: back to its place if it had to move, else it sits and stares.
                            if(--cat.timer <= 0)
                            {
                                tx = cat_fishing_spots[i].x;
                                ty = cat_fishing_spots[i].y;
                                cat.timer = 60;
                            }

                            if(cat.x == cat_fishing_spots[i].x && cat.y == cat_fishing_spots[i].y)
                            {
                                cat.left = true;
                                cat.pose = CAT_SIT;
                            }
                        }
                        else if(--cat.timer <= 0)
                        {
                            // Round Lillian: off for a stroll (a few cells, all the way) now and then, else a groom,
                            // a nap or a sit, each held a good while (a pose a second looked uncanny).
                            int roll = rand_range(0, 99);
                            cat.timer = rand_range(180, 360);

                            if(roll < 50 || bn::abs(cat.x - cat_owner->x) + bn::abs(cat.y - cat_owner->y) >
                                            world_cat_home_radius)      // (a scene sent it off: back home)
                            {
                                tx = cat_owner->x + rand_range(-world_cat_home_radius, world_cat_home_radius);
                                ty = cat_owner->y + rand_range(-1, 1);
                            }
                            else
                            {
                                cat.pose = roll < 70 ? CAT_GROOM : roll < 85 ? CAT_SLEEP : CAT_SIT;
                                cat.timer += cat.pose == CAT_SLEEP ? 300 : 0;
                            }
                        }

                        if(tx >= 0 && ! (tx == cat.x && ty == cat.y) && (dodges || cat_rest[i] == 0))
                        {
                            cell_path path;
                            auto walkable = [&](int x, int y) {
                                return hurry ? cat_fits(x, y, i, true) && (dodges || ! mover_coming(x, y)) : cat_can_walk(x, y, i);
                            };

                            if(walkable(tx, ty) && find_path(cat.x, cat.y, tx, ty, walkable, path) && path.length &&
                               (dodges || ! player_on(path.x[0], path.y[0])) &&     // (never onto your cell)
                               (i != easton || easton_does != easton_job::GREET || path.length <= EASTON_GREET_WALK))
                            {
                                cat_steps(cat, path.x[0], path.y[0], hurry);

                                if(! hurry && ! follows && path.length > 1)
                                {
                                    cat.goal_x = tx;
                                    cat.goal_y = ty;
                                }

                                frame = cat_base(i) + CAT_WALK;     // (no 1-frame sit between cells)
                            }
                            else if(! (i == easton && easton_does == easton_job::GREET))
                            {
                                cat_rest[i] = 8;
                            }
                            else
                            {
                                easton_does = easton_job::NONE;     // (no way to you, or a long one: later perhaps)
                                easton_wait = 60;
                            }
                        }

                        if(cat.move_left == 0)
                        {
                            // (grooming holds its one pose: swapping to the upright sit and back every 20 frames
                            // made the cats flicker between two shapes)
                            frame = cat_pose_frame(i);

                            if(cat.pose != EASTON_BUTT)
                            {
                                cat.butt_x = 0;
                                cat.butt_y = 0;
                            }
                            else if((cat.timer / 8) % 2)
                            {
                                // Bonk: his head pushes at them, and again.
                                place_cat_sprite(cat, world_x(cat.x) + cat.butt_x * 3, world_y(cat.y) + 8 + cat.butt_y * 3);
                            }
                        }
                    }

                    if(frame != cat.shown)
                    {
                        cat.shown = frame;
                        set_cat_frame(i, frame);
                    }

                    cat.sprite.set_horizontal_flip(cat.left);
                }
            };

            // --- chimney smoke, like the Ice Fishing cabin's (fishing.cpp update_smoke(); stage 4: it was fast and choppy):
            // four soft puffs per chimney (make_world.py CHIMNEYS), one every 30 frames, each rising slowly (0.3 px a frame)
            // and drifting a little to the right (0.2 px), growing and thinning out (world_fx 12-14), gone after 110
            // frames. Over the top layer (BG priority 1, z -1, the pair the "!" bubbles use: no new sprite sort layer).
            constexpr int SMOKE_PER_CHIMNEY = 4;
            constexpr int SMOKE_LIFE = 120;         // frames from the chimney top until a puff starts again
            constexpr int SMOKE_SHOWN = 110;        // ... it's gone (faded out) for the last few
            constexpr int SMOKE_GROW = 36;          // frames per puff size
            constexpr int SMOKE_FRAME = 12;         // world_fx: the first (smallest) puff
            bn::vector<bn::sprite_ptr, world_chimney_count * SMOKE_PER_CHIMNEY> smoke;
            int smoke_frame[world_chimney_count * SMOKE_PER_CHIMNEY];

            auto make_smoke = [&]() {
                smoke.clear();

                for(int i = 0; i < world_chimney_count * SMOKE_PER_CHIMNEY; ++i)
                {
                    bn::sprite_ptr puff = bn::sprite_items::world_fx.create_sprite(0, 0, SMOKE_FRAME);
                    puff.set_camera(camera);
                    puff.set_bg_priority(1);
                    puff.set_z_order(-1);
                    puff.set_visible(false);
                    smoke.push_back(puff);
                    smoke_frame[i] = SMOKE_FRAME;
                }
            };
            make_smoke();

            auto animate_smoke = [&]() {
                int t0 = frame_count();

                // (half the puffs each frame, the other half the next: the position comes from the time, so each puff
                // still moves smoothly, and it halves the CPU cost)
                for(int i = t0 % 2; i < smoke.size(); i += 2)
                {
                    const world_point& chimney = world_chimneys[i / SMOKE_PER_CHIMNEY];
                    // (each chimney's puffs are 30 frames apart, and the chimneys are out of step with each other)
                    int t = (t0 + (i % SMOKE_PER_CHIMNEY) * SMOKE_LIFE / SMOKE_PER_CHIMNEY + (i / SMOKE_PER_CHIMNEY) * 37) %
                            SMOKE_LIFE;
                    bn::sprite_ptr& puff = smoke[i];
                    puff.set_visible(t < SMOKE_SHOWN);
                    puff.set_position(bn::fixed(chimney.x - HALF_MAP) + bn::fixed(t) / 5,             // 0.2 px a frame
                                      bn::fixed(chimney.y - HALF_MAP - 6) - bn::fixed(t * 3) / 10);    // 0.3 px a frame
                    int frame = SMOKE_FRAME + bn::min(t / SMOKE_GROW, 2);

                    if(frame != smoke_frame[i])     // (new tiles only when the puff grows: cheaper)
                    {
                        puff.set_tiles(bn::sprite_items::world_fx.tiles_item(), frame);
                        smoke_frame[i] = frame;
                    }
                }
            };

            // --- Crumb, once he has joined you in Gingerbread Jump, leans out of the Gingerbread Tower's upper window and
            // waves now and then (world_fx 67-69, decision 0102). Over the top layer, like the smoke; nobody can stand
            // in front of it.
            constexpr int CRUMB_FRAME = 67;
            constexpr int CRUMB_X = 168, CRUMB_Y = 55;      // map pixels (make_world.py paint_star_tower(): its window)
            constexpr int CRUMB_CYCLE = 300, CRUMB_WAVES = 128;
            bn::optional<bn::sprite_ptr> crumb;
            int crumb_frame = CRUMB_FRAME;

#ifdef SBT_CLIMB_BABY
            bool crumb_here = SBT_CLIMB_BABY;
#else
            bool crumb_here = progress::climb_baby_joined();
#endif

            if(crumb_here)
            {
                crumb = bn::sprite_items::world_fx.create_sprite(CRUMB_X - HALF_MAP, CRUMB_Y - HALF_MAP, CRUMB_FRAME);
                crumb->set_camera(camera);
                crumb->set_bg_priority(1);
                crumb->set_z_order(-1);
            }

            auto animate_crumb = [&]() {
                if(! crumb)
                {
                    return;
                }

                int t = frame_count() % CRUMB_CYCLE;
                int frame = CRUMB_FRAME + (t < CRUMB_WAVES ? 1 + (t / 16) % 2 : 0);

                if(frame != crumb_frame)
                {
                    crumb_frame = frame;
                    crumb->set_tiles(bn::sprite_items::world_fx.tiles_item(), frame);
                }
            };

            // --- the igloo's fisher (Billy, or Lillian when you're him) holds a short rod over the hole in the ice in
            // front of them (world_fx 15). Only when someone stands there. Nothing on the top layer is near it.
            bn::optional<bn::sprite_ptr> igloo_rod;

            for(npc& n : npcs)
            {
                if(n.x == world_igloo_fisher_spot.x && n.y == world_igloo_fisher_spot.y)
                {
                    // (the grip is in their hands; the line drops into the hole, which make_world.py draws 4 px up
                    // from its cell, at their feet)
                    igloo_rod = bn::sprite_items::world_fx.create_sprite(
                        world_igloo_hole.x * CELL + CELL / 2 - HALF_MAP, world_igloo_hole.y * CELL - 5 - HALF_MAP, 15);
                    igloo_rod->set_camera(camera);
                    igloo_rod->set_bg_priority(1);      // (in front of them; the pair the "!" bubbles use)
                    igloo_rod->set_z_order(-1);
                }
            }

            // --- living town 2 (decision 0048): everyone does their own thing at their own spot.
            //   - Alyssa's spot is on the pony: she rides it back and forth along its lane (decision 0051).
            //   - Ella's spot is just west of the lane: when the pony rests at that end, she brushes it.
            //   - Aiden's spot is beside his snowman (world_snowmen[AIDEN_SNOWMAN]): he pats snow onto it, and talking
            //     to him (or to the snowman) lets you pick its hat, scarf and nose.
            //   - Bo bounces a ping pong ball on his paddle.
            //   - The igloo's fisher really fishes: the bobber bobs, now and then it's pulled under, and every other
            //     bite a little fish flips out of the hole into the fish cooler.
            // All of it is just for show: nothing here blocks a cell or changes the save.
            auto find_person = [&](int character) -> npc* {
                for(npc& n : npcs)
                {
                    if(n.character == character)
                    {
                        return &n;
                    }
                }

                return nullptr;     // (you're them)
            };

            npc* rider = find_person(chr::ALYSSA);
            npc* groomer = find_person(chr::ELLA);
            npc* builder = find_person(chr::AIDEN);
            npc* bouncer = find_person(chr::BO);

            // A small pseudo-random number from a counter (the same every run: the dev tour stays repeatable).
            auto jumble = [](int n) {
                unsigned v = unsigned(n) * 2654435761u;
                return int((v >> 16) & 0x7fff);
            };

            // The pony (decision 0051: no paddock any more): ridden back and forth along the lane (world_ride_lane_y,
            // HORSE_X .. HORSE_FAR_X) on open snow. It blocks only the cells it stands on (pony_covers(), see blocked()),
            // and it never walks into anyone: someone in its way, it waits, then turns round (like Cheng). It only
            // starts moving in the walk loop, so a scene's paths stay right. After a few runs it rests at the west end,
            // facing Ella (her spot is just west of the lane), and she brushes it. Without a rider it rests there all
            // the time (you feed and pat it).
            constexpr int HORSE_FAR_X = world_horse_far.x - HALF_MAP;
            constexpr int RIDE_RUNS = 4;            // runs (end to end) before a rest
            constexpr int REST_FRAMES = 300;        // the rest at the west end (Ella brushes)
            constexpr int PONY_PATIENCE = 60;       // frames it waits for you to get out of its way, then turns
            int pony_way = 0;                       // -1 riding west (towards the house), 1 east; 0 resting
            int pony_runs = 0;
            int pony_rest = ! rider ? 0 : groomer ? REST_FRAMES / 2 : REST_FRAMES * 2;
            int pony_wait = 0;
            bool pony_stopped = false;              // (a chat with the rider stops it where it is)
            bool pony_waiting = false;              // (someone's in its way)
            bool pony_brushed = false;              // (Ella's brushing it: it keeps its head up, no grazing)
            bn::fixed pony_print_x = pony_x;        // where it last left a hoofprint (one every 12 px, decision 0052)
            int pony_prints = 0;
            bn::fixed rider_dx = 0, rider_dy = 0;   // the rider off the saddle: Alyssa hopping down or up (rider_hops())
            bn::optional<bn::sprite_ptr> brush;
            bn::optional<bn::sprite_ptr> pony_note;

            if(rider)
            {
                rider->sprite.set_tiles(character_sprite(rider->character).tiles_item(), FRAME_SIDE_SIT);
            }

            // (Ella's, or yours when you're her)
            {
                brush = bn::sprite_items::world_fx.create_sprite(0, 0, 59);
                brush->set_camera(camera);
                brush->set_bg_priority(PRIORITY_IN_FRONT);
                brush->set_z_order(-1);
                brush->set_visible(false);
            }

            auto pony_resting_west = [&]() {
                return pony_way == 0 && pony_x == HORSE_X;
            };

            // Puts the pony (and its rider) where pony_x says. The rider's cell (for talking, snowballs, bumping) is the
            // one under the pony's middle.
            auto place_pony = [&](bool facing_left) {
                horse.set_position(pony_x, HORSE_Y);
                horse.set_horizontal_flip(facing_left);
                sort_sprite(horse, is_behind_something(horse.x(), horse.y()));

                if(rider)
                {
                    // (FRAME_SIDE_SIT: the rider's seat on the saddle, a little behind the pony's middle)
                    rider->sprite.set_position(pony_x + (facing_left ? 2 : -2) + rider_dx, HORSE_Y - 13 + rider_dy);
                    rider->sprite.set_horizontal_flip(facing_left);
                    rider->sprite.set_bg_priority(horse.bg_priority());
                    rider->x = (pony_x.integer() + HALF_MAP) / CELL;
                    rider->y = world_ride_lane_y;
                }
            };

            place_pony(true);

            auto pony_tick = [&](bool may_start) {
                if(rider && ! pony_stopped)
                {
                    if(pony_way == 0)
                    {
                        if(may_start && --pony_rest <= 0)
                        {
                            pony_way = pony_x == HORSE_X ? 1 : -1;
                            pony_runs = 0;
                        }
                    }
                    else if(may_start)
                    {
                        // The cell it would step onto next (the one its front edge reaches): free?
                        bn::fixed next_x = pony_x + bn::fixed(pony_way) / 2;
                        int edge = (next_x.integer() + HALF_MAP + (pony_way > 0 ? 15 : -16)) / CELL;
                        npc* there = npc_at(edge, world_ride_lane_y);
                        bool in_way = ! pony_covers(edge, world_ride_lane_y) &&
                                      (player_on(edge, world_ride_lane_y) || (there && there != rider) ||
                                       solid_tile(layout_at(edge, world_ride_lane_y)));
                        // (a cat too, if it's boxed in there: they get out of its way, cat_flees())
                        bool cat = ! in_way && (cat_in_way(edge, world_ride_lane_y) || cat_in_way(edge, world_ride_lane_y - 1));
                        pony_waiting = in_way || cat;

                        if(in_way || cat)
                        {
                            if(++pony_wait > (cat ? CAT_PATIENCE : PONY_PATIENCE))
                            {
                                pony_wait = 0;
                                pony_way = -pony_way;
                                SB_EV("living town: the pony turns round at ", rider->x, ",", rider->y);
                            }
                        }
                        else
                        {
                            pony_wait = 0;
                            pony_x = next_x;

                            if(bn::abs(pony_x - pony_print_x) >= 12)
                            {
                                // under its back hooves, the near and far side in turn, the toe pointing the way it
                                // walks (the print's toe is to the right: mirrored when it walks left)
                                pony_print_x = pony_x;
                                bool near_side = (pony_prints++ & 1) == 0;
                                int hx = pony_x.integer() + (pony_way > 0 ? -8 : 8);
                                leave_print(hx, HORSE_Y + 13 + (near_side ? 2 : -1), PRINT_HOOF, pony_way < 0);
                            }

                            if(pony_x <= HORSE_X || pony_x >= HORSE_FAR_X)
                            {
                                pony_x = pony_x <= HORSE_X ? bn::fixed(HORSE_X) : bn::fixed(HORSE_FAR_X);
                                ++pony_runs;

                                if(pony_runs >= RIDE_RUNS && pony_x == HORSE_X)
                                {
                                    pony_way = 0;
                                    pony_rest = groomer ? REST_FRAMES : REST_FRAMES * 2;    // (you're Ella: time to brush it)
                                }
                                else
                                {
                                    pony_way = -pony_way;
                                }
                            }
                        }
                    }
                }

                // (resting at the west end, it turns to face Ella)
                bool facing_left = pony_way < 0 || (pony_way == 0 && pony_x == HORSE_X);
                place_pony(facing_left);
                int t = frame_count();

                // Ella brushes it while it rests at her end (or all the time without a rider).
                bool brushing = groomer && ! scripted && ! react.holds(groomer) && groomer->x == world_npc_spots[groomer->spot].x &&
                                groomer->y == world_npc_spots[groomer->spot].y && (! rider || pony_resting_west());
                pony_brushed = brushing;

                constexpr int GROOM_NUDGE = 2;      // (Ella stands 2 px nearer the pony, so the brush reaches it)
                constexpr int BRUSH_DX = 14;        // the brush sprite's centre from Ella's (tuned on screenshots)
                constexpr int BRUSH_DY = 6;

                if(groomer)
                {
                    if(brushing)
                    {
                        // Ella faces the pony (east) with her arm out (chr_ella 12-13: the arm reaches 1 px further
                        // in 13) and the brush in her hand, on the pony's chest: a stroke (down and back up) every
                        // 32 frames, and every 8th stroke a pause with her arm in.
                        int k = t % 32;
                        bool reach = k >= 8 && k < 24;
                        bool pause = (t / 32) % 8 == 7;
                        groomer->sprite.set_tiles(character_sprite(groomer->character).tiles_item(),
                                                  ELLA_GROOM_FRAME + (reach && ! pause ? 1 : 0));
                        groomer->sprite.set_horizontal_flip(false);
                        groomer->sprite.set_x(world_x(world_npc_spots[groomer->spot].x) + GROOM_NUDGE);
                        // (the brush's handle in her hand: frame 12's hand is at sprite x 13-14, 13's one lower and
                        // 1 px further, so the brush follows her hand)
                        brush->set_position(groomer->sprite.x() + BRUSH_DX + (reach ? 1 : 0),
                                            groomer->sprite.y() + BRUSH_DY + (reach ? 1 : 0));
                        brush->set_visible(! pause);
                    }
                    else
                    {
                        brush->set_visible(false);

                        // (at her spot while it's ridden: she stands and watches it, arm down)
                        if(! scripted && groomer->x == world_npc_spots[groomer->spot].x &&
                           groomer->y == world_npc_spots[groomer->spot].y)
                        {
                            groomer->sprite.set_tiles(character_sprite(groomer->character).tiles_item(), FRAME_SIDE);
                            groomer->sprite.set_horizontal_flip(false);
                            groomer->sprite.set_x(world_x(groomer->x));
                        }
                    }
                }

                // A happy note from the pony now and then while it's brushed.
                if(brushing && t % 150 == 40 && ! pony_note)
                {
                    pony_note = bn::sprite_items::world_fx.create_sprite(HORSE_X - 12, HORSE_Y - 22, 62);
                    pony_note->set_camera(camera);
                    pony_note->set_bg_priority(1);
                    pony_note->set_z_order(-1);
                }

                if(pony_note)
                {
                    int age = (t - 40) % 150;

                    if(age >= 40 || ! brushing)
                    {
                        pony_note.reset();
                    }
                    else
                    {
                        pony_note->set_position(HORSE_X - 12 + (age / 10) % 2, HORSE_Y - 22 - age / 4);
                    }
                }
            };

            // Aiden's snowman (world_snowmen[AIDEN_SNOWMAN]): a hat, a scarf and a nose, each its own sprite
            // (world_fx; progress::aiden_snowman()). The other snowmen keep their one outfit each.
            constexpr int AIDEN_SNOWMAN = 1;
            constexpr int aiden_hat_frames[progress::AIDEN_SNOWMAN_HATS] = { -1, 7, 53, 54 };
            constexpr int aiden_scarf_frames[progress::AIDEN_SNOWMAN_SCARVES] = { -1, 8, 55, 56 };
            constexpr int aiden_nose_frames[progress::AIDEN_SNOWMAN_NOSES] = { -1, 57, 58 };
            bn::optional<bn::sprite_ptr> aiden_parts[3];

            auto dress_aiden_snowman = [&](const progress::snowman_design& d) {
                const world_cell& s = world_snowmen[AIDEN_SNOWMAN];
                int frames[3] = { aiden_hat_frames[d.hat], aiden_scarf_frames[d.scarf], aiden_nose_frames[d.nose] };
                // (the hat and scarf sit like the outfits' 1 and 2; the nose frame's (8, 8) on the drawn carrot)
                int dys[3] = { outfit_dy[1] - (d.hat >= 2 ? 1 : 0), outfit_dy[2], -6 };   // (the Santa hat and
                                                                                         // beanie sit a pixel higher)

                for(int i = 0; i < 3; ++i)
                {
                    if(frames[i] < 0)
                    {
                        aiden_parts[i].reset();
                        continue;
                    }

                    bn::fixed x = world_x(s.x);
                    bn::fixed y = s.y * CELL - HALF_MAP + dys[i];

                    if(! aiden_parts[i])
                    {
                        aiden_parts[i] = bn::sprite_items::world_fx.create_sprite(x, y, frames[i]);
                        aiden_parts[i]->set_camera(camera);
                        aiden_parts[i]->set_bg_priority(TOP_LAYER_PRIORITY);
                        aiden_parts[i]->set_z_order(ORNAMENT_Z);
                    }

                    aiden_parts[i]->set_tiles(bn::sprite_items::world_fx.tiles_item(), frames[i]);
                    aiden_parts[i]->set_position(x, y);
                }
            };

            outfits[AIDEN_SNOWMAN].reset();     // (its old one-outfit save isn't shown any more)
            dress_aiden_snowman(progress::aiden_snowman());

            // Aiden faces his snowman and pats snow onto it now and then (a little puff of snow).
            bn::optional<bn::sprite_ptr> snow_puff;

            auto builder_tick = [&]() {
                if(! builder || scripted)
                {
                    return;
                }

                const world_npc_spot& spot = world_npc_spots[builder->spot];

                if(builder->x != spot.x || builder->y != spot.y)
                {
                    snow_puff.reset();
                    return;
                }

                // Aiden kneels in the snow with his hands on it and pats it now and then (chr_aiden 12-13, decision
                // 0051: he looked like he was walking into it). 3 px closer, so the hands touch it.
                int t = frame_count() % 200;
                bool left = world_snowmen[AIDEN_SNOWMAN].x < builder->x;
                bool pat = t >= 150 && (t / 8) % 2 == 0;
                int frame = pat ? AIDEN_BUILD_FRAME + 1 : AIDEN_BUILD_FRAME;
                builder->sprite.set_tiles(character_sprite(builder->character).tiles_item(), frame);
                builder->sprite.set_horizontal_flip(left);
                builder->sprite.set_x(world_x(spot.x) + (left ? -3 : 3));

                if(t == 156)
                {
                    snow_puff = bn::sprite_items::world_fx.create_sprite(
                        world_x(world_snowmen[AIDEN_SNOWMAN].x) + (left ? 5 : -5), world_y(spot.y) + 4, 61);
                    snow_puff->set_camera(camera);
                    snow_puff->set_bg_priority(1);
                    snow_puff->set_z_order(-1);
                }
                else if(t == 186)
                {
                    snow_puff.reset();
                }
            };

            // Bo's paddle and ball (in his right hand, on your left when he faces you): the ball goes up and down. The
            // golden paddle once you've given it to him (decision 0108). sort_people() sorts them with him.
            constexpr int BO_PADDLE_FRAME = 51, GOLDEN_PADDLE_FRAME = 70;
            bn::optional<bn::sprite_ptr> bo_paddle;
            bn::optional<bn::sprite_ptr> bo_ball;

            auto bounce_tick = [&]() {
                if(! bouncer)
                {
                    return;
                }

                const world_npc_spot& spot = world_npc_spots[bouncer->spot];
                bool home = bouncer->x == spot.x && bouncer->y == spot.y && ! scripted &&
                            ! react.holds(bouncer);     // (looking at you: the paddle's away)

                if(! home)
                {
                    bo_paddle.reset();
                    bo_ball.reset();
                    return;
                }

                bn::fixed bx = world_x(spot.x);
                bn::fixed by = world_y(spot.y);

                if(! bo_paddle)
                {
                    bo_paddle = bn::sprite_items::world_fx.create_sprite(
                        bx - 7, by, progress::malong_cheered() ? GOLDEN_PADDLE_FRAME : BO_PADDLE_FRAME);
                    bo_ball = bn::sprite_items::world_fx.create_sprite(bx - 6, by - 6, 52);

                    bo_paddle->set_camera(camera);
                    bo_paddle->set_bg_priority(bouncer->sprite.bg_priority());
                    bo_ball->set_camera(camera);
                    bo_ball->set_bg_priority(bouncer->sprite.bg_priority());
                }

                constexpr int PERIOD = 26;
                int k = frame_count() % PERIOD;
                int h = 16 * 4 * k * (PERIOD - k) / (PERIOD * PERIOD);
                // (the handle in his hand, about 6 px below his middle; the ball comes back down onto the blade)
                bo_paddle->set_position(bx - 8, by + 5 + (k < 2 ? 1 : 0));
                bo_ball->set_position(bx - 7, by + 1 - h);
            };

            // The igloo's fisher: the bobber bobs (world_fx 15 and 47), a bite pulls it under (48, a splash), and
            // every other bite a fish flips out of the hole and into the fish cooler beside them.
            constexpr int ROD_X = world_igloo_hole.x * CELL + CELL / 2 - HALF_MAP;
            constexpr int ROD_Y = world_igloo_hole.y * CELL - 5 - HALF_MAP;
            constexpr int BOBBER_X = ROD_X + 4, BOBBER_Y = ROD_Y + 6;
            // (v0.6.1 round 2: the cooler is right beside the fisher on his left, below the igloo's right end: the
            // fish arc over from the hole into it)
            constexpr int COOLER_X = world_igloo_cooler.x * CELL + CELL / 2 - HALF_MAP;
            constexpr int COOLER_Y = world_igloo_cooler.y * CELL + 6 - HALF_MAP;
            int fish_wait = 240;                    // frames until the next bite
            int fish_bite = 0;                      // > 0: the bite (and the catch) in progress
            int fish_bites = 0;
            bn::optional<bn::sprite_ptr> fish_fx;   // the splash, then the fish in the air

            auto fishing_tick = [&]() {
                if(! igloo_rod || ! igloo_rod->visible() || scripted)
                {
                    fish_fx.reset();
                    return;
                }

                constexpr int BITE = 36;            // frames the bobber is under
                constexpr int FLIGHT = 34;          // frames the fish flies to the cooler
                int t = frame_count();

                if(fish_bite == 0)
                {
                    igloo_rod->set_tiles(bn::sprite_items::world_fx.tiles_item(), (t / 22) % 2 ? 47 : 15);

                    if(--fish_wait <= 0)
                    {
                        fish_bite = 1;
                        ++fish_bites;
                    }

                    return;
                }

                bool catches = fish_bites % 2 == 0;
                int b = fish_bite++;

                if(b == 1)
                {
                    igloo_rod->set_tiles(bn::sprite_items::world_fx.tiles_item(), 48);
                    fish_fx = bn::sprite_items::world_fx.create_sprite(BOBBER_X, BOBBER_Y - 4, 50);
                    fish_fx->set_camera(camera);
                    fish_fx->set_bg_priority(1);
                    fish_fx->set_z_order(-1);
                }
                else if(b == 1 + BITE / 2)
                {
                    igloo_rod->set_tiles(bn::sprite_items::world_fx.tiles_item(), (b / 4) % 2 ? 48 : 47);
                }
                else if(b == BITE)
                {
                    igloo_rod->set_tiles(bn::sprite_items::world_fx.tiles_item(), 15);

                    if(catches && fish_fx)
                    {
                        fish_fx->set_tiles(bn::sprite_items::world_fx.tiles_item(), 49);
                    }
                    else
                    {
                        fish_fx.reset();
                        fish_bite = 0;
                        fish_wait = 200 + jumble(fish_bites) % 260;
                    }
                }
                else if(b > BITE && fish_fx)
                {
                    int k = b - BITE;
                    bn::fixed p = bn::fixed(k) / FLIGHT;
                    bn::fixed x = BOBBER_X + (COOLER_X - BOBBER_X) * p;
                    bn::fixed y = BOBBER_Y + (COOLER_Y - BOBBER_Y) * p - bn::fixed(22) * p * (1 - p) * 4;
                    fish_fx->set_position(x, y);
                    fish_fx->set_horizontal_flip((k / 6) % 2);

                    if(k >= FLIGHT)
                    {
                        fish_fx.reset();
                        fish_bite = 0;
                        fish_wait = 200 + jumble(fish_bites) % 260;
                        SB_EV("living town: the fisher caught a fish, bite ", fish_bites);
                    }
                }
            };

            if(rider || groomer || builder || bouncer)
            {
                SB_EV("living town 2:", rider ? " rider " : "", rider ? character_name(rider->character) : "",
                      groomer ? " groomer " : "", groomer ? character_name(groomer->character) : "",
                      builder ? " builder " : "", builder ? character_name(builder->character) : "",
                      bouncer ? " bouncer Bo" : "");
            }

            // --- the family's idles (decision 0074): at the big tree Adam takes photos and Charly plays on his handheld; at
            // the Chen house Lillian pets her cats and gives Pepper treats. Only they themselves, on their own spot, in the
            // walk loop. Anything else (a talk, a scene, a menu, a snowball, looking at you) puts it all away at once:
            // family_stop(). It comes back after FAMILY_REST quiet frames.
            constexpr int FAMILY_REST = 120;

            struct family_idle
            {
                npc* who = nullptr;
                int quiet = 0;          // frames on their spot with nothing going on
                int t = 0;              // frames into what they're doing
                int length = 0;         // ... and how long it takes
                int turn = 0;           // how many times they've done it
                int view = DIR_RIGHT;   // Adam: which way he takes the photo
                int shown = -1;         // the idle frame they show (-1: none, they just stand)
            };

            family_idle photos, games;

            for(npc* guide : guides)
            {
                if(guide)
                {
                    (guide->character == chr::ADAM ? photos : games).who = guide;
                }
            }

            struct
            {
                npc* who = nullptr;     // Lillian at her own spot (not at the igloo, not you)
                int quiet = 0;
                int wait = 0;           // frames until she calls a cat
                int turn = 0;           // even: a treat (and pets) for Pepper; odd: pets for Begonia
                int cat = -1;           // who she's called (-1: nobody)
                int side = 1;           // the cat's side of her: -1 left, 1 right
                int t = -1;             // frames since the cat got there (-1: it's on its way)
                int patience = 0;       // frames she waits for it
                int shown = -1;
                bool heart = false;     // the heart (start_heart()) is hers right now, not Easton's
            }
            cat_time;

            if(cat_owner && ! cats_fish)
            {
                cat_time.who = cat_owner;
            }

            auto family_show = [&](npc& n, int& shown, int frame, bool flip) {
                if(frame != shown || n.sprite.horizontal_flip() != flip)
                {
                    shown = frame;
                    n.sprite.set_tiles(character_sprite(n.character).tiles_item(), frame);
                    n.sprite.set_horizontal_flip(flip);
                }
            };

            auto hide_heart = [&]() {
                if(cat_time.heart)
                {
                    cat_time.heart = false;
                    end_heart();
                }
            };

            // Lillian stands up and lets the cat go.
            auto end_cat_time = [&]() {
                hide_heart();

                if(cat_time.shown >= 0)
                {
                    cat_time.shown = -1;
                    cat_time.who->sprite.set_tiles(character_sprite(chr::LILLIAN).tiles_item(), FRAME_DOWN);
                    cat_time.who->sprite.set_horizontal_flip(false);
                    cat_time.who->sprite.set_position(world_x(cat_time.who->x), world_y(cat_time.who->y));
                }

                if(cat_time.cat >= 0)
                {
                    cat_state& cat = cats[cat_time.cat];
                    cat.pose = CAT_SIT;
                    cat.goal_x = -1;
                    cat.timer = cat.timer < 0 ? cat.timer : 90;
                    cat_time.cat = -1;
                }

                cat_time.wait = rand_range(300, 540);
            };

            // Puts the camera, the handheld and the treats away at once: everyone just stands there, facing down.
            auto family_stop_one = [&](family_idle& f) {
                f.quiet = 0;

                if(f.shown >= 0)
                {
                    f.shown = -1;
                    f.who->sprite.set_tiles(character_sprite(f.who->character).tiles_item(), FRAME_DOWN);
                    f.who->sprite.set_horizontal_flip(false);
                    SB_EV("family idle: ", character_name(f.who->character), " stops");
                }
            };

            auto family_stop_cats = [&]() {
                cat_time.quiet = 0;

                if(cat_time.cat >= 0 || cat_time.shown >= 0)
                {
                    end_cat_time();
                    SB_EV("family idle: Lillian stops");
                }
            };

            auto family_stop = [&]() {
                family_stop_one(photos);
                family_stop_one(games);
                family_stop_cats();
            };

            // Text boxes freeze the map: nobody may be frozen with a camera in their hands. (Every text box of this scene
            // goes through here.)
            auto message = [&](const bn::string_view& line1, const bn::string_view& line2 = "",
                               const bn::string_view& line3 = "") {
                family_stop();
                sb::message(line1, line2, line3);
            };

            // May `n` (on their spot (x, y)) go on with their idle? Counts their quiet frames.
            auto family_quiet = [&](const npc& n, int x, int y, int& quiet, bool may_start) {
                if(! may_start || scripted || town_hold == &n || react.holds(&n) || n.x != x || n.y != y)
                {
                    return false;
                }

                quiet = bn::min(quiet + 1, FAMILY_REST);
                return true;
            };

            auto photo_tick = [&](bool may_start) {
                npc* n = photos.who;

                if(! n)
                {
                    return;
                }

                if(! family_quiet(*n, world_guide_spots[0].x, world_guide_spots[0].y, photos.quiet, may_start))
                {
                    family_stop_one(photos);
                    return;
                }

                if(photos.quiet < FAMILY_REST)
                {
                    return;
                }

                constexpr int AIM = 46, FLASH = 7, LOWER = 16, CHECK = 80, NOD = 9;

                if(photos.shown < 0 || ++photos.t >= photos.length)
                {
                    if(photos.shown < 0)
                    {
                        SB_EV("family idle: Adam takes photos");
                    }

                    photos.t = 0;
                    photos.length = rand_range(260, 400);   // (one photo, then the camera waits at his chest)
                    ++photos.turn;

                    // You walking by (close, and not behind him), or Cheng jogging past; else the tree.
                    photos.view = world_guide_spots[0].x < world_tree_front.x ? DIR_RIGHT : DIR_LEFT;

                    auto passing = [&](int x, int y) {
                        int dx = x - n->x, dy = y - n->y;

                        if(bn::abs(dx) > 6 || dy < 0 || dy > 4 || (dy == 0 && dx == 0))
                        {
                            return false;
                        }

                        photos.view = dy >= bn::abs(dx) ? DIR_DOWN : dx < 0 ? DIR_LEFT : DIR_RIGHT;
                        return true;
                    };

                    if(photos.turn % 3 != 0 && ! passing(cell_x, cell_y) && jogger)
                    {
                        passing(jogger->x, jogger->y);
                    }
                }

                int t = photos.t - 50;
                int frame = 0;

                if(t >= 0 && t < AIM + FLASH + LOWER)
                {
                    frame = (photos.view == DIR_DOWN ? 1 : 3) + (t >= AIM && t < AIM + FLASH ? 1 : 0);
                }
                else if(t >= 0 && (t -= AIM + FLASH + LOWER) < CHECK + NOD * 4)
                {
                    frame = t < CHECK || ((t - CHECK) / NOD) % 2 ? 5 : 0;       // a look at the photo, then two nods
                }

                family_show(*n, photos.shown, ADAM_PHOTO_FRAME + frame,
                            photos.view == DIR_LEFT && (frame == 3 || frame == 4));
            };

            auto game_tick = [&](bool may_start) {
                npc* n = games.who;

                if(! n)
                {
                    return;
                }

                if(! family_quiet(*n, world_guide_spots[1].x, world_guide_spots[1].y, games.quiet, may_start))
                {
                    family_stop_one(games);
                    return;
                }

                if(games.quiet < FAMILY_REST)
                {
                    return;
                }

                constexpr int OVER = 50;        // the end of a round: a fist in the air, or a wince

                if(games.shown < 0 || ++games.t >= games.length)
                {
                    if(games.shown < 0)
                    {
                        SB_EV("family idle: Charly plays on his handheld");
                    }

                    games.t = 0;
                    games.length = rand_range(260, 460) + OVER;
                    games.turn = rand_range(0, 1);
                }

                // (the thumbs: quick presses with a pause now and then)
                int beat = (games.t / 9) % 11;
                int frame = games.t >= games.length - OVER ? 2 + games.turn : beat < 7 ? beat % 2 : beat == 9 ? 1 : 0;
                family_show(*n, games.shown, CHARLY_GAME_FRAME + frame, false);
            };

            // Lillian calls a cat to the cell beside her: a treat for Pepper (she crouches and holds it out until Pepper's
            // there, who eats it), or just petting (Begonia gets pats on the butt, her favourite).
            auto cat_time_tick = [&](bool may_start) {
                npc* n = cat_time.who;

                if(! n)
                {
                    return;
                }

                if(! family_quiet(*n, world_npc_spots[n->spot].x, world_npc_spots[n->spot].y, cat_time.quiet, may_start))
                {
                    family_stop_cats();
                    return;
                }

                if(cat_time.quiet < FAMILY_REST)
                {
                    return;
                }

                constexpr int EAT = 100, PET = 190;

                if(cat_time.cat < 0)
                {
                    if(--cat_time.wait > 0 || cats.size() - (easton >= 0 ? 1 : 0) < LILLIANS_CATS)
                    {
                        return;
                    }

                    int k = cat_time.turn % 2;
                    cat_state& cat = cats[k];
                    int side = cat.sprite.x() < n->sprite.x() ? -1 : 1;     // (the side it's on already, if it's free)

                    for(int tries = 0; tries < 2; ++tries, side = -side)
                    {
                        int x = n->x + side;

                        if(cat.move_left == 0 && cat_can_walk(x, n->y, k) && ! player_on(x, n->y) && cat.goal_x < 0)
                        {
                            cat_time.cat = k;
                            cat_time.side = side;
                            cat_time.t = -1;
                            cat_time.patience = 600;
                            cat.pose = CAT_SIT;
                            cat.timer = 1000;
                            SB_EV("family idle: Lillian calls ", cat_names[k], cat_time.turn % 2 ? "" : " for a treat");
                            break;
                        }
                    }

                    if(cat_time.cat < 0)
                    {
                        cat_time.wait = 30;
                        return;
                    }
                }

                if(react.holds_animal(thing::CAT, cat_time.cat))
                {
                    family_stop_cats();     // (it's looking at you)
                    return;
                }

                bool treat = cat_time.turn % 2 == 0;
                cat_state& cat = cats[cat_time.cat];
                int spot_x = n->x + cat_time.side;

                if(cat.x != spot_x || cat.y != n->y)
                {
                    // On its way. You in between, or it had to hop out of your way: she gives up and tries again later.
                    if(cat_time.t >= 0 || --cat_time.patience <= 0 || player_on(spot_x, n->y))
                    {
                        end_cat_time();
                        return;
                    }

                    // (asked again twice a second if something was in its way: finding a path costs time)
                    if(cat.move_left == 0 && cat.goal_x < 0 && cat_time.patience % 30 == 29)
                    {
                        cat.goal_x = spot_x;
                        cat.goal_y = n->y;
                    }
                }
                else if(cat.move_left == 0)
                {
                    if(++cat_time.t == 0)
                    {
                        SB_EV("family idle: ", cat_names[cat_time.cat], treat ? " gets a treat" : " gets petted");
                    }

                    cat.goal_x = -1;
                    cat.timer = 1000;
                }

                int t = cat_time.t;
                int eat = treat ? EAT : 0;

                if(t >= eat + PET)
                {
                    ++cat_time.turn;
                    end_cat_time();
                    return;
                }

                if(t >= 0)
                {
                    // Eating: facing her, nibbling. Petted: Pepper shuts her eyes and purrs, her head on Lillian's side.
                    // Begonia gets butt pats: front down, butt up on Lillian's side (decision 0079).
                    cat.left = t < eat ? cat_time.side > 0 : cat_time.side < 0;
                    cat.pose = ! treat ? butt_pose(t) : t >= eat ? CAT_PURR : (t / 10) % 2 ? CAT_GROOM : CAT_WALK;

                    if(t == eat + 30 && heart_age < 0)
                    {
                        start_heart(cat, 14);       // (none if something else has the sprite)
                        cat_time.heart = heart_age >= 0;
                    }
                    else if(heart_age < 0)
                    {
                        cat_time.heart = false;     // (it floated away)
                    }
                }

                if(t >= 0 || treat)
                {
                    int frame = t < eat ? 2 : ((t - eat) / 14) % 2;
                    family_show(*n, cat_time.shown,
                                treat ? LILLIAN_CAT_FRAME + frame : pat_frame(bn::sprite_items::chr_lillian, frame),
                                cat_time.side < 0);
                    // (a step nearer the cat, so her hand is on it, and a pixel down, so she's drawn in front of it)
                    n->sprite.set_position(world_x(n->x) + cat_time.side * (! treat ? PAT_NEAR : frame == 2 ? 2 : 4),
                                           world_y(n->y) + 1);
                }
            };

            // Everything in the living town, once a frame: in the walk loop (`may_start`), and in scenes (idle()), where
            // nobody starts a new step.
            auto living_tick = [&](bool may_start) {
                keep_clear();

                if(jogger && jog.move_left == 0)
                {
                    // (right above his next cell his head would pass over it; after a while he does go on then)
                    const world_cell& c = world_jog_route[(g_jog_index + g_jog_way + world_jog_route_count) %
                                                          world_jog_route_count];
                    jog.cat_ahead = cat_in_way(c.x, c.y) || (jog.cat_wait < CAT_PATIENCE / 2 && cat_in_way(c.x, c.y - 1));
                }

                jog_tick(may_start && (town_hold == nullptr || town_hold != jogger) && ! react.holds(jogger));
                knit_tick();
                cat_tick(may_start);
                pony_tick(may_start && (town_hold == nullptr || town_hold != rider));
                builder_tick();
                bounce_tick();
                fishing_tick();
                photo_tick(may_start);
                game_tick(may_start);
                cat_time_tick(may_start);
            };

            // --- the King of the Pond trophy (world_trophy, 32x16) hangs over the igloo's doorway once anyone has caught
            // the King (progress::king_caught_count(); stage 4, decision 0026). The igloo is on the ground layer and nothing
            // on the top layer is near it; it's on the pair the rod and the "!" bubbles use, so whoever walks along the
            // igloo's back (feet right above it) stays behind it.
            bn::optional<bn::sprite_ptr> igloo_trophy;

            // Since decision 0037 it goes up when the fisher hangs it (fisher_hangs_trophy(), the first time you're back
            // on the map after a catch): until then it isn't there.
            auto make_igloo_trophy = [&]() {
                igloo_trophy = bn::sprite_items::world_trophy.create_sprite(world_igloo_trophy.x - HALF_MAP,
                                                                            world_igloo_trophy.y - HALF_MAP);
                igloo_trophy->set_camera(camera);
                igloo_trophy->set_bg_priority(1);
                igloo_trophy->set_z_order(-1);
            };

            if(progress::king_caught_count() > 0 && progress::king_trophy_hung())
            {
                make_igloo_trophy();
            }

            // --- a glint twinkles on every game's doormat now and then (world_door_glint 0, 1, 2, 1, 0: a sparkle that
            // comes and fades, twice, at two spots on the mat), a little more often when you're near, so you can tell
            // there's something there to stand on (map polish 5, decision 0031: it replaced the stage 4 badges over the
            // doors, which caught the eye too much). On the ground between the two map layers, under everyone: the pair
            // the footprints use (BG priority 3, z 2), so no new sprite sort layer, and the world sprite palette.
            bn::vector<bn::sprite_ptr, GAME_COUNT> door_glints;
            int glint_frame[GAME_COUNT];            // the frame each one shows (so the tiles change only when it does)

            for(int game = 0; game < GAME_COUNT; ++game)
            {
                bn::sprite_ptr glint = bn::sprite_items::world_door_glint.create_sprite(0, 0);
                glint.set_camera(camera);
                glint.set_bg_priority(GROUND_PRIORITY);
                glint.set_z_order(2);
                glint.set_visible(false);
                door_glints.push_back(glint);
                glint_frame[game] = 0;
            }

            auto animate_door_glints = [&]() {
                // Where a glint can be on the mat (its centre, from the mat cell's top left: on the red inside).
                constexpr int spots[6][2] = { { 5, 6 }, { 10, 9 }, { 8, 5 }, { 5, 10 }, { 11, 6 }, { 8, 9 } };
                constexpr int frames[5] = { 0, 1, 2, 1, 0 };
                constexpr int STEP = 5;                 // frames per glint frame: a glint lasts 25 frames
                constexpr int SECOND = 32;              // the second glint starts this many frames after the first

                for(int game = 0; game < door_glints.size(); ++game)
                {
                    if(game == react.glint)
                    {
                        continue;       // (lent to a thing you face: react_twinkle())
                    }

                    const world_cell& mat = world_doormats[game];
                    bool near = bn::abs(mat.x - cell_x) + bn::abs(mat.y - cell_y) <= 3;
                    int period = near ? 70 : 170;       // one pair of glints every this many frames
                    int t = frame_count() + game * 47;  // (each mat out of step with the others)
                    int cycle = t / period;
                    int phase = t % period;
                    int k = phase < SECOND ? 0 : 1;
                    int f = (phase - k * SECOND) / STEP;
                    bn::sprite_ptr& glint = door_glints[game];

                    if(f < 5)
                    {
                        const int* spot = spots[(cycle * 2 + k + game) % 6];
                        glint.set_position(mat.x * CELL + spot[0] - HALF_MAP + 1, mat.y * CELL + spot[1] - HALF_MAP + 1);
                        glint.set_visible(true);

                        if(frames[f] != glint_frame[game])
                        {
                            glint.set_tiles(bn::sprite_items::world_door_glint.tiles_item(), frames[f]);
                            glint_frame[game] = frames[f];
                        }
                    }
                    else
                    {
                        glint.set_visible(false);
                    }
                }
            };

            // The twinkle on a thing you face (decision 0072): the glint sprite of the doormat furthest from you (far off
            // the screen), lent for one glint, so it costs no sprite. Over everything, on the pair the "!" bubbles use.
            auto end_twinkle = [&]() {
                if(react.glint >= 0)
                {
                    bn::sprite_ptr& glint = door_glints[react.glint];
                    glint.set_visible(false);
                    glint.set_bg_priority(GROUND_PRIORITY);
                    glint.set_z_order(2);
                    react.glint = -1;
                }
            };

            auto start_twinkle = [&](int x, int y) {        // (its centre, in map pixels)
                end_twinkle();
                int furthest = -1;

                for(int game = 0; game < door_glints.size(); ++game)
                {
                    int d = bn::abs(world_doormats[game].x - cell_x) + bn::abs(world_doormats[game].y - cell_y);

                    if(d > furthest)
                    {
                        furthest = d;
                        react.glint = game;
                    }
                }

                react.glint_age = 0;
                bn::sprite_ptr& glint = door_glints[react.glint];
                glint.set_position(x - HALF_MAP + 1, y - HALF_MAP + 1);
                glint.set_bg_priority(1);
                glint.set_z_order(-1);
            };

            auto animate_twinkle = [&]() {
                constexpr int frames[5] = { 0, 1, 2, 1, 0 };
                constexpr int STEP = 5;

                if(react.glint < 0)
                {
                    return;
                }

                int f = react.glint_age++ / STEP;
                int first = react.to.what == thing::PLAQUE ? 0 : 3;     // (gold, which reads on snow too; on the golden
                                                                        // trophy the doormats' white one)

                if(f >= 5)
                {
                    end_twinkle();
                    return;
                }

                bn::sprite_ptr& glint = door_glints[react.glint];
                glint.set_visible(true);
                glint.set_tiles(bn::sprite_items::world_door_glint.tiles_item(), first + frames[f]);
                glint_frame[react.glint] = -1;
            };

            // --- little animations: the pony grazes, the reindeer look around
            int horse_override = -1;     // >= 0: show this horse frame (while it is being fed)

            // A petted reindeer (0 = reindeer_a, 1 = reindeer_b, -1 none) looks up with a glowing red nose for
            // `deer_glow` more frames (world_fx 10 on its nose, blinking).
            int deer_petted = -1;
            int deer_glow = 0;
            bn::optional<bn::sprite_ptr> deer_nose;

            auto animate_animals = [&]() {
                animate_smoke();
                animate_crumb();
                animate_door_glints();
                animate_twinkle();
                constexpr int horse_pattern[16] = { 0, 0, 0, 0, 0, 1, 1, 2, 1, 1, 2, 1, 1, 0, 0, 0 };
                constexpr int deer_pattern[12] = { 0, 0, 0, 1, 1, 1, 1, 0, 0, 2, 2, 0 };
                int t = frame_count();
                int hf = horse_override >= 0 ? horse_override :
                         rider && pony_way != 0 && ! pony_stopped && ! pony_waiting ? 3 + (t / 8) % 2 :   // (walking)
                         rider && (pony_way != 0 || pony_stopped) ? 0 :                // (head up, waiting)
                         pony_brushed ? ((t / 20) % 16 == 9 ? 2 : 0) :                 // (brushed: head up, a chew)
                         horse_pattern[(t / 20) % 16];
                horse.set_tiles(bn::sprite_items::world_horse.tiles_item(),
                                hf + (progress::bells_unlocked() ? PONY_HARNESS_FRAMES : 0));
                reindeer_a.set_tiles(bn::sprite_items::world_reindeer.tiles_item(),
                                     deer_petted == 0 || react.holds_animal(thing::REINDEER, 0) ? 0 :
                                     deer_pattern[(t / 24) % 12]);
                reindeer_b.set_tiles(bn::sprite_items::world_reindeer.tiles_item(),
                                     deer_petted == 1 || react.holds_animal(thing::REINDEER, 1) ? 0 :
                                     deer_pattern[(t / 24 + 5) % 12]);

                if(deer_nose)
                {
                    if(deer_glow > 0)
                    {
                        // Frame 0 (head up) has its nose at pixel (30, 9) of the 32x32 picture.
                        --deer_glow;
                        const bn::sprite_ptr& deer = deer_petted == 1 ? reindeer_b : reindeer_a;
                        deer_nose->set_position(deer.x() + 14, deer.y() - 6);
                        deer_nose->set_visible((deer_glow / 6) % 4 != 0);
                    }
                    else
                    {
                        deer_nose.reset();
                        deer_petted = -1;
                    }
                }
            };

            auto clear_info = [&]() {
                info_place.clear();
                info_game.clear();
                info_best.clear();
                info_hint.clear();
                shown_place = -2;
                panel_clear();
            };

            // --- the ornaments sparkle, the "!" over the guides bobs
            bool guide_news = false;

            auto update_news = [&]() {
                guide_news = progress::pending_handover_game() >= 0 || ! progress::intro_seen() ||
                             (g_hint_key >= 0 && g_hint_key != progress_key());
            };

            update_news();

            auto end_sparkle = [&]() {
                if(sparkle_on)
                {
                    sparkle_on = false;
                    effect.set_visible(false);
                }
            };

            auto animate_extras = [&]() {
                constexpr int SPARKLE_FRAMES = 9;

                // The hidden presents glint every 36-44 frames (each on its own beat), for 6 frames.
                for(int i = 0; i < world_present_count; ++i)
                {
                    if(presents[i])
                    {
                        int beat = (frame_count() + i * 11) % (36 + i * 2);

                        if(beat == 0 || beat == 6)
                        {
                            presents[i]->set_tiles(bn::sprite_items::world_fx.tiles_item(),
                                                   (beat == 0 ? PRESENT_GLINT_FRAME : PRESENT_FRAME) + i);
                        }
                    }
                }

                if(gold_ornaments.empty())
                {
                    end_sparkle();
                }
                else if(--sparkle_timer == SPARKLE_FRAMES && ! effect.visible())
                {
                    const bn::sprite_ptr& shiny = ornaments[gold_ornaments[rand_range(0, gold_ornaments.size() - 1)]];
                    sparkle_on = true;
                    effect.set_tiles(bn::sprite_items::world_ornaments.tiles_item(), 23);
                    effect.set_bg_priority(TOP_LAYER_PRIORITY);
                    effect.set_z_order(ORNAMENT_Z);
                    effect.set_position(shiny.x() + 4, shiny.y() - 4);
                    effect.set_visible(true);
                }
                else if(sparkle_timer <= 0)
                {
                    end_sparkle();
                    sparkle_timer = rand_range(60, 100) + SPARKLE_FRAMES;
                }

                constexpr int bob[4] = { 0, -1, -2, -1 };
                int lift = bob[(frame_count() / 12) % 4];

                for(int g = 0; g < 2; ++g)
                {
                    npc* guide = guides[g];
                    bool show = guide && guide_news && ! scripted && guide->x == world_guide_spots[g].x &&
                                guide->y == world_guide_spots[g].y;
                    bubbles[g].set_visible(show);

                    if(show)
                    {
                        // The bubble's tail points down at the guide's head.
                        bubbles[g].set_position(guide->sprite.x() + 3, guide->sprite.y() - 25 + lift);
                    }
                }
            };

            // While you sit on a bench the snow falls heavier: a few extra flakes, and all of them fall faster.
            // (Each flake costs about 2% CPU a frame, so only a few extra.)
            bn::optional<snowfall> heavy_snow;

            // A snowball in the air or splatted (decision 0109): sort_people() puts it in its place every frame, like
            // everything else in town. `line` is where it stands on the ground (a map sprite y, like someone's feet): it's
            // in front of everyone and everything on that line or higher, and behind everyone and everything lower.
            struct snow_state
            {
                bn::optional<bn::sprite_ptr> sprite;    // (none: no snowball about)
                const bn::sprite_ptr* on = nullptr;     // splatted on this person or animal: goes where they go, right in
                bn::fixed on_x, on_y;                   // front of them (the splat's centre from theirs)
                int line = 0;
                int depth = 2;                          // against the top layer, as world_depth: 1 behind it, 2 either
            };

            snow_state thrown;

            // Draw order between people (the player and everyone on the map, including Adam and Charly while
            // they walk around in a scene). Of two people whose sprites overlap, the one standing lower on the
            // screen must be drawn in front. Butano only has a few sort layers, so everyone uses z -1, 0 or 1:
            // -1 = in front of someone higher up it overlaps, 1 = behind someone lower down, 0 = both or neither.
            // The horse and the reindeer keep their own z, but people still sort against them.
            // Runs every frame of normal play and of every scripted scene (idle() calls it).
            auto sort_people = [&]() {
                // Everyone who can overlap, by where their feet are (the cats are 16 px tall, everyone else 32, with
                // the feet on the bottom of the cell), worked out once a frame.
                // (half_width: 8 for the 16 px wide people and cats, 16 for the 32 px wide pony and reindeer.)
                struct box { int x, feet, height, half_width; bool visible; };
                box boxes[max_npcs + CAT_COUNT + 4];
                int count = 0;

                auto add = [&](const bn::sprite_ptr& sprite, int height, int half_width, bool visible) {
                    boxes[count++] = { sprite.x().integer(), sprite.y().integer() + height / 2, height, half_width,
                                       visible };
                };

                add(player, 32, 8, player.visible());

                for(const npc& n : npcs)
                {
                    // (Alyssa on the pony is part of the pony's box, below: she sorts with it, never on her own.)
                    add(n.sprite, 32, 8, n.sprite.visible() && &n != rider);
                }

                for(const cat_state& cat : cats)
                {
                    add(cat.sprite, 16, cat.sprite.dimensions().width() > 16 ? EASTON_HALF_WIDTH : 8, cat.sprite.visible());
                }

                // The pony and its rider sort as one: their feet are the pony's hooves, and the box reaches up to
                // the rider's head (13 px above the pony's top; place_pony()), so someone just behind the pony whose
                // feet are level with the rider's chest still counts as behind (round 9, decision 0057).
                constexpr int RIDER_RISE = 13;
                int pony_box = count;
                boxes[count++] = { horse.x().integer(), horse.y().integer() + 16, rider ? 32 + RIDER_RISE : 32, 16,
                                   horse.visible() };
                add(reindeer_a, 32, 16, reindeer_a.visible());
                add(reindeer_b, 32, 16, reindeer_b.visible());

                auto touching = [&](const box& a, const box& b) {
                    return bn::abs(a.x - b.x) < a.half_width + b.half_width &&
                           a.feet - a.height < b.feet && b.feet - b.height < a.feet;
                };

                auto z_for = [&](int me, int alone_z) {
                    bool higher_one = false;    // overlaps someone standing higher (I go in front)
                    bool lower_one = false;     // overlaps someone standing lower (I go behind)
                    const box& m = boxes[me];

                    for(int i = 0; i < count; ++i)
                    {
                        const box& o = boxes[i];

                        if(i != me && o.visible && o.feet != m.feet && touching(o, m))
                        {
                            (o.feet < m.feet ? higher_one : lower_one) = true;
                        }
                    }

                    if(higher_one && lower_one)
                    {
                        return 0;
                    }

                    return higher_one ? -1 : lower_one ? 1 : alone_z;
                };

                // (The order of `boxes`: the player, the npcs, the cats, the pony, the reindeer.)
                player.set_z_order(z_for(0, -1));

                for(int i = 0; i < npcs.size(); ++i)
                {
                    npcs[i].sprite.set_z_order(z_for(1 + i, 0));
                }

                if(rider)
                {
                    rider->sprite.set_z_order(-1);      // (on the pony: always in front of it; decision 0048)
                }

                // The pony, with or without a rider (decision 0085: as Alyssa nobody rides it, and it was drawn over you
                // just above the Stable's roof). In front of the pony but behind the top layer (there the roof's snowy
                // ridge is in front of you): the pony goes behind the top layer too, so the z order decides (nothing
                // on the top layer reaches the riding lane). The same for anyone else standing there.
                sort_sprite(horse, is_behind_something(horse.x(), horse.y()));

                for(int k = 0; k < pony_box; ++k)
                {
                    const bn::sprite_ptr& other = k == 0 ? player : k <= npcs.size() ? npcs[k - 1].sprite :
                                                  cats[k - 1 - npcs.size()].sprite;

                    if(boxes[k].visible && boxes[k].feet >= boxes[pony_box].feet &&
                       other.bg_priority() == PRIORITY_BEHIND && touching(boxes[k], boxes[pony_box]))
                    {
                        horse.set_bg_priority(PRIORITY_BEHIND);
                    }
                }

                if(player.visible() && touching(boxes[0], boxes[pony_box]))
                {
                    // You and the pony (decisions 0051, 0057): the pony is z 0 and its rider -1, so overlapping them
                    // you're behind both (1) while your feet are higher than its hooves, and in front of both (-2)
                    // once they're level or lower, at every point of its ride.
                    player.set_z_order(boxes[0].feet < boxes[pony_box].feet ? 1 : -2);

                    // Behind it but in front of the top layer while it's behind it (never on the open lane,
                    // but just in case): the BG priority would win over the z order, so match it.
                    if(boxes[0].feet < boxes[pony_box].feet && horse.bg_priority() == PRIORITY_BEHIND &&
                       player.bg_priority() != PRIORITY_BEHIND)
                    {
                        if(int depth = depth_at(player.x(), player.y()); depth >= 0 && (depth & 2))
                        {
                            player.set_bg_priority(PRIORITY_BEHIND);
                        }
                    }
                }

                // Everyone round the pony and its rider (decision 0109: a guide walking past tied with the rider, or with the
                // pony). With someone else than you in front of them, the pony and rider go one further back (1 and 0). Of
                // the people in front (and whoever stands in front of those) the highest is -1 and the others -2; of the
                // people behind (and whoever stands behind those) the lowest is next to the pony and the others are 2.
                {
                    const box& pony = boxes[pony_box];
                    int people = 1 + npcs.size();
                    int front_feet = 0, behind_feet = 0;
                    bool passing = false, behind = false, in_front = false;

                    // 1: in front of the pony, -1: behind it, 0: not touching it (or level with it: Ella, brushing it).
                    auto side = [&](int k) {
                        const box& b = boxes[k];
                        return ! b.visible || ! pony.visible || ! touching(b, pony) ? 0 :
                               b.feet < pony.feet ? -1 : b.feet > pony.feet || k == 0 ? 1 : 0;
                    };

                    for(int k = 0; k < people; ++k)
                    {
                        int feet = boxes[k].feet;

                        if(int s = side(k); s > 0)
                        {
                            front_feet = in_front ? bn::min(front_feet, feet) : feet;
                            in_front = true;
                            passing |= k > 0;
                        }
                        else if(s < 0)
                        {
                            behind_feet = behind ? bn::max(behind_feet, feet) : feet;
                            behind = true;
                        }
                    }

                    horse.set_z_order(passing ? 1 : 0);

                    if(rider && passing)
                    {
                        rider->sprite.set_z_order(0);
                    }

                    for(int k = 0; (passing || behind) && k < people; ++k)
                    {
                        const box& b = boxes[k];
                        int s = side(k);

                        for(int j = 0; ! s && b.visible && b.feet != pony.feet && j < people; ++j)
                        {
                            if(int other = side(j); other && touching(b, boxes[j]) &&
                               (other > 0 ? b.feet > boxes[j].feet : b.feet < boxes[j].feet))
                            {
                                s = other;
                            }
                        }

                        bn::sprite_ptr& person = k == 0 ? player : npcs[k - 1].sprite;

                        if(s > 0 && passing)
                        {
                            person.set_z_order(b.feet == front_feet ? -1 : -2);
                        }
                        else if(s < 0)
                        {
                            person.set_z_order(b.feet == behind_feet && ! passing ? 1 : 2);
                        }
                    }
                }

                if(rider)
                {
                    rider->sprite.set_bg_priority(horse.bg_priority());
                }

                // You, in front of the front reindeer with a cat in front of you (you're 0 then, like it): both reindeer go
                // one further back.
                {
                    const box& deer = boxes[pony_box + 2];
                    bool behind = player.visible() && player.z_order() == 0 && deer.feet < boxes[0].feet &&
                                  touching(boxes[0], deer);
                    reindeer_a.set_z_order(behind ? 2 : 1);
                    reindeer_b.set_z_order(behind ? 1 : 0);
                }

                // The cats fit in between the people round them, now that those have their z (round 9, decision 0057:
                // Adam saw a cat on Lillian's head): behind everyone lower that it overlaps, in front of everyone higher.
                // When both can't be (three in a stack), behind wins: a cat is never drawn over someone lower.
                for(int i = 0; i < cats.size(); ++i)
                {
                    const box& m = boxes[1 + npcs.size() + i];
                    int above_lowest = -2;      // the smallest z that is behind everyone lower (-2: no one lower)
                    int below_highest = 2;      // the largest z in front of everyone higher (2: no one higher)

                    for(int k = 0; k < count; ++k)
                    {
                        const box& o = boxes[k];
                        bool other_cat = k > npcs.size() && k <= npcs.size() + cats.size();

                        if(other_cat || ! o.visible || o.feet == m.feet || ! touching(o, m))
                        {
                            continue;
                        }

                        int z = k == 0 ? player.z_order() : k <= npcs.size() ? npcs[k - 1].sprite.z_order() :
                                k == pony_box ? horse.z_order() : k == pony_box + 1 ? reindeer_a.z_order() :
                                reindeer_b.z_order();

                        if(o.feet > m.feet)
                        {
                            above_lowest = bn::max(above_lowest, z + 1);
                        }
                        else
                        {
                            below_highest = bn::min(below_highest, z - 1);
                        }
                    }

                    int z = above_lowest > -2 ? above_lowest : below_highest < 2 ? below_highest : 0;
                    cats[i].sprite.set_z_order(bn::max(-1, bn::min(z, 2)));    // (2: the ornaments' and footprints' layer)
                }

                // Ella's brush (by the pony's head) goes with the pony: in front of the top layer or behind it.
                if(brush)
                {
                    brush->set_bg_priority(horse.bg_priority());
                }

                auto overlaps = [](const bn::sprite_ptr& a, const bn::sprite_ptr& b) {
                    return bn::abs(a.x() - b.x()) < 16 && bn::abs(a.y() - b.y()) < 32;
                };

                // The z order can't sort two people on different BG priorities: when the lower one (in front) is
                // behind the top layer (a lamp or roof in front of them) and the higher one isn't, the higher one
                // would be drawn over them. If nothing on the top layer overlaps the higher one there (the depth
                // table's "either" bit), put them behind the top layer too, so the z order decides.
                auto close_gap = [&](bn::sprite_ptr& back, const bn::sprite_ptr& front) {
                    if(&back != &front && back.visible() && front.visible() && overlaps(back, front) &&
                       back.y() < front.y() && front.bg_priority() == PRIORITY_BEHIND &&
                       back.bg_priority() != PRIORITY_BEHIND)
                    {
                        if(int depth = depth_at(back.x(), back.y()); depth >= 0 && (depth & 2))
                        {
                            back.set_bg_priority(PRIORITY_BEHIND);
                        }
                    }
                };

                for(npc& n : npcs)
                {
                    close_gap(n.sprite, player);
                    close_gap(player, n.sprite);

                    for(const npc& other : npcs)
                    {
                        close_gap(n.sprite, other.sprite);
                    }
                }

                // The cats against people on a different BG priority (round 9, decision 0057): a cat standing higher
                // than someone it overlaps who is behind the top layer (a roof, a tree's branches) goes behind it too,
                // so the z order (the cat at 1) puts it behind them, not on their head. Worked out afresh each frame
                // from where the cat stands (place_cat_sprite() only does it while it walks).
                for(cat_state& cat : cats)
                {
                    int reach = 8 + (cat.sprite.dimensions().width() > 16 ? EASTON_HALF_WIDTH : 8);
                    sort_sprite(cat.sprite, is_behind_something(cat.sprite.x(), cat.sprite.y() - 8));

                    if(! cat.sprite.visible())
                    {
                        continue;
                    }

                    if(cat.sprite.bg_priority() == PRIORITY_BEHIND)
                    {
                        // ... and the other way round: a cat lower than someone in front of the top layer, where
                        // nothing on the top layer overlaps the cat (the depth table's "either" bit), comes in front of
                        // it too, so that person isn't drawn over it.
                        auto under = [&](const bn::sprite_ptr& person) {
                            int cat_feet = cat.sprite.y().integer() + 8;
                            int feet = person.y().integer() + 16;
                            return person.visible() && person.bg_priority() != PRIORITY_BEHIND && feet < cat_feet &&
                                   cat_feet - 16 < feet && bn::abs(person.x() - cat.sprite.x()) < reach;
                        };

                        bool front = under(player);

                        for(const npc& n : npcs)
                        {
                            front = front || (&n != rider && under(n.sprite));
                        }

                        if(int depth = depth_at(cat.sprite.x(), cat.sprite.y() - 8);
                           front && depth >= 0 && (depth & 2))
                        {
                            cat.sprite.set_bg_priority(PRIORITY_IN_FRONT);
                        }

                        continue;
                    }

                    auto on_top_of = [&](const bn::sprite_ptr& person) {
                        int cat_feet = cat.sprite.y().integer() + 8;
                        int feet = person.y().integer() + 16;
                        return person.visible() && person.bg_priority() == PRIORITY_BEHIND && cat_feet < feet &&
                               feet - 32 < cat_feet && bn::abs(person.x() - cat.sprite.x()) < reach;
                    };

                    bool behind = on_top_of(player);

                    for(const npc& n : npcs)
                    {
                        behind = behind || (&n != rider && on_top_of(n.sprite));
                    }

                    if(behind)
                    {
                        cat.sprite.set_bg_priority(PRIORITY_BEHIND);
                    }
                }

                // Bo's paddle and ball go with him (decision 0108): on his BG priority, in front of him and of anyone
                // higher up or beside him, behind everyone lower. No z between two people is free, so they share one
                // and go to the front of it, then whoever is lower on that z goes in front of them.
                if(bo_paddle && bo_ball)
                {
                    const box& bo = boxes[1 + (bouncer - npcs.data())];
                    const box props = { bo.x - 7, bo.feet, 36, 5, true };   // (the ball at its highest to his feet)
                    int z = bouncer->sprite.z_order();

                    auto sprite_of = [&](int k) -> bn::sprite_ptr& {
                        return k == 0 ? player : k <= npcs.size() ? npcs[k - 1].sprite : cats[k - 1 - npcs.size()].sprite;
                    };

                    for(int lower = 0; lower < 2; ++lower)      // (the lower ones last: they win)
                    {
                        for(int k = 0; k < pony_box; ++k)
                        {
                            if(boxes[k].visible && (boxes[k].feet > props.feet) == lower && touching(boxes[k], props))
                            {
                                int other = sprite_of(k).z_order();
                                z = lower ? bn::max(z, other) : bn::min(z, other);
                            }
                        }
                    }

                    for(bn::sprite_ptr* prop : { &*bo_paddle, &*bo_ball })
                    {
                        prop->set_bg_priority(bouncer->sprite.bg_priority());
                        prop->set_z_order(z);
                        prop->put_above();
                    }

                    for(int k = 0; k < pony_box; ++k)
                    {
                        if(boxes[k].visible && boxes[k].feet > props.feet && touching(boxes[k], props) &&
                           sprite_of(k).z_order() == z)
                        {
                            sprite_of(k).put_above();
                        }
                    }
                }

                // Something small between the people and animals it overlaps (a hidden present, a snowball): in front of
                // everyone whose feet are higher than its `line`, behind everyone lower (decision 0109). `depth`: its
                // world_depth bits against the top layer. When either is fine it goes where the people round it are, as
                // the BG priority wins over the z order. `level_wins`: in front of someone standing on the same line.
                auto fit_between = [&](bn::sprite_ptr& sprite, int top, int bottom, int line, int depth, bool level_wins) {
                    int x = sprite.x().integer();
                    int above_lowest = -3, below_highest = 3;       // (as the cats, above)
                    bool lower_behind = false, higher_in_front = false;

                    for(int k = 0; k < count; ++k)
                    {
                        const box& o = boxes[k];

                        if(! o.visible || bn::abs(o.x - x) >= o.half_width + 8 || o.feet <= top || o.feet - o.height >= bottom)
                        {
                            continue;
                        }

                        const bn::sprite_ptr& other = k == 0 ? player : k <= npcs.size() ? npcs[k - 1].sprite :
                                                      k < pony_box ? cats[k - 1 - npcs.size()].sprite :
                                                      k == pony_box ? horse : k == pony_box + 1 ? reindeer_a : reindeer_b;
                        bool other_behind = other.bg_priority() == PRIORITY_BEHIND;

                        if(o.feet > line || (o.feet == line && ! level_wins))
                        {
                            above_lowest = bn::max(above_lowest, other.z_order() + 1);
                            lower_behind |= other_behind;
                        }
                        else
                        {
                            // (the pony's rider is one in front of it)
                            below_highest = bn::min(below_highest, other.z_order() - (k == pony_box && rider ? 2 : 1));
                            higher_in_front |= ! other_behind;
                        }
                    }

                    int z = above_lowest > -3 ? above_lowest : below_highest < 3 ? below_highest : 0;
                    sprite.set_z_order(bn::max(-2, bn::min(z, 2)));
                    sort_sprite(sprite, depth & 2 ? lower_behind || ((depth & 1) && ! higher_in_front) : depth & 1);
                };

                // The hidden presents: you standing below one (your feet behind a tree, say) had it drawn over your face.
                for(int i = 0; i < world_present_count; ++i)
                {
                    if(presents[i] && bn::abs(presents[i]->x() - cam_x) < 136 && bn::abs(presents[i]->y() - cam_y) < 104)
                    {
                        int y = presents[i]->y().integer();
                        fit_between(*presents[i], y - 8, y + 8, y + 8, world_present_depth[i], false);

                        // One that has to be behind the top layer (a roof's edge in front of it), with you above it: you go
                        // behind too (depth_audit.py checks that you always can).
                        if(presents[i]->bg_priority() == PRIORITY_BEHIND && player.bg_priority() != PRIORITY_BEHIND &&
                           boxes[0].feet < y + 8 && boxes[0].feet > y - 8 && bn::abs(player.x() - presents[i]->x()) < 16)
                        {
                            if(int depth = depth_at(player.x(), player.y()); depth >= 0 && (depth & 2))
                            {
                                player.set_bg_priority(PRIORITY_BEHIND);
                            }
                        }
                    }
                }

                if(thrown.sprite)
                {
                    if(thrown.on)
                    {
                        thrown.sprite->set_position(thrown.on->x() + thrown.on_x, thrown.on->y() + thrown.on_y);
                        thrown.sprite->set_bg_priority(thrown.on->bg_priority());
                        thrown.sprite->set_z_order(thrown.on->z_order());
                    }
                    else
                    {
                        // (the ball and the splat: 7 px up from the centre to 5 px down)
                        int y = thrown.sprite->y().integer();
                        fit_between(*thrown.sprite, y - 7, y + 5, thrown.line, thrown.depth, true);
                    }

                    thrown.sprite->put_above();       // (of everything else with its z order: whoever it hit, a snowman's hat)
                }

#ifdef SB_DEV
                // The hidden presents against you (decision 0109), on any part of a step.
                for(int i = 0; i < world_present_count; ++i)
                {
                    if(presents[i] && player.visible() && bn::abs(player.x() - presents[i]->x()) < 14)
                    {
                        int feet = presents[i]->y().integer() + 8;

                        if(boxes[0].feet > feet - 14 && boxes[0].feet - 26 < feet && boxes[0].feet != feet)
                        {
                            devlog::check_draw_order(character_name(player_character()), boxes[0].feet,
                                                     player.bg_priority(), player.z_order(), "present", feet,
                                                     presents[i]->bg_priority(), presents[i]->z_order());
                        }
                    }
                }

                // Dev ROM: the player against everyone, the animals too, and the guides (who walk in scenes)
                // against the townsfolk. "CHECK FAIL draw_order ..." for a pair drawn the wrong way round.
                const char* player_name = character_name(player_character());

                for(const npc& n : npcs)
                {
                    if(&n != rider)     // (the rider is checked with the pony, below)
                    {
                        devlog::check_draw_order(player_name, player, character_name(n.character), n.sprite);
                    }

                    if(n.spot >= world_npc_spot_count)
                    {
                        for(const npc& other : npcs)
                        {
                            if(&other != &n && &other != rider && &n != rider)
                            {
                                devlog::check_draw_order(character_name(n.character), n.sprite,
                                                         character_name(other.character), other.sprite);
                            }
                        }
                    }
                }

                // Everyone else against the pony and its rider, who sort as one.
                for(int k = 1; k <= npcs.size(); ++k)
                {
                    const npc& n = npcs[k - 1];

                    if(boxes[k].visible && horse.visible() && touching(boxes[k], boxes[pony_box]))
                    {
                        devlog::check_draw_order(character_name(n.character), boxes[k].feet, n.sprite.bg_priority(),
                                                 n.sprite.z_order(), "horse", boxes[pony_box].feet, horse.bg_priority(),
                                                 horse.z_order());

                        if(rider)
                        {
                            devlog::check_draw_order(character_name(n.character), boxes[k].feet, n.sprite.bg_priority(),
                                                     n.sprite.z_order(), character_name(rider->character),
                                                     boxes[pony_box].feet, rider->sprite.bg_priority(),
                                                     rider->sprite.z_order());
                        }
                    }
                }

                // (The pony is 32 px wide: checked wherever its box touches yours, not just within 16 px.)
                if(player.visible() && touching(boxes[0], boxes[pony_box]))
                {
                    devlog::check_draw_order(player_name, boxes[0].feet, player.bg_priority(), player.z_order(),
                                             "horse", boxes[pony_box].feet, horse.bg_priority(), horse.z_order());
                }

                // The rider sorts as part of the pony: by the pony's hooves, over the pony's box up to her head.
                if(rider && player.visible() && touching(boxes[0], boxes[pony_box]))
                {
                    devlog::check_draw_order(player_name, player.y().round_integer(), player.bg_priority(),
                                             player.z_order(), character_name(rider->character),
                                             horse.y().round_integer(), rider->sprite.bg_priority(),
                                             rider->sprite.z_order());
                }

                // The cats against everyone they overlap ("CHECK FAIL draw_order Pepper ..."), by their feet (a cat's
                // centre is 8 px below a person's on the same cell).
                for(int i = 0; i < cats.size(); ++i)
                {
                    const cat_state& cat = cats[i];
                    const box& c = boxes[1 + npcs.size() + i];

                    auto check_cat = [&](const char* name, const bn::sprite_ptr& person, const box& p) {
                        if(c.visible && p.visible && touching(c, p))
                        {
                            devlog::check_draw_order(cat_name(i), c.feet, cat.sprite.bg_priority(),
                                                     cat.sprite.z_order(), name, p.feet, person.bg_priority(),
                                                     person.z_order());
                        }
                    };

                    check_cat(player_name, player, boxes[0]);

                    for(int k = 0; k < npcs.size(); ++k)
                    {
                        check_cat(character_name(npcs[k].character), npcs[k].sprite, boxes[1 + k]);
                    }
                }
                devlog::check_draw_order(player_name, player, "reindeer_a", reindeer_a);
                devlog::check_draw_order(player_name, player, "reindeer_b", reindeer_b);

                // ... and everyone against the depth audit's table: in front of or behind the top layer (trees,
                // houses, lamps) the right way for where they stand ("CHECK FAIL draw_order_map ...").
                auto check_depth = [](const char* name, const bn::sprite_ptr& sprite) {
                    int depth = depth_at(sprite.x(), sprite.y());

                    if(sprite.visible() && depth >= 0 && ! (depth & 2))
                    {
                        devlog::check_depth(name, sprite.x().integer() + HALF_MAP,
                                            sprite.y().integer() + HALF_MAP + FEET_OFFSET,
                                            sprite.bg_priority() == PRIORITY_BEHIND, depth & 1);
                    }
                };

                check_depth(player_name, player);

                for(const npc& n : npcs)
                {
                    check_depth(character_name(n.character), n.sprite);
                }
#endif
            };

#ifdef SBT_MAP_SCENE_AUDIT
            // The overlap check (decision 0075), every frame of the map, scenes included: two of you, the people, the cats and
            // the pony on one cell, or a cat under someone's feet for a while ("CHECK FAIL overlap <a> <b> <cell> <scene>").
            // In a scene where people walk, also a cat half hidden right behind you or someone who walked up.
            constexpr int AUDIT_ALL = 1 + max_npcs + CAT_COUNT + 1;     // you, the people, the cats, the pony
            unsigned char audit_count[AUDIT_ALL][CAT_COUNT + 1 + max_npcs + 1] = {};     // frames each pair has overlapped

            auto scene_audit = [&]() {
                struct thing_at { const char* name; int x, y; const bn::sprite_ptr* sprite; bool walks; };
                bn::vector<thing_at, AUDIT_ALL> all;
                all.push_back({ character_name(player_character()), cell_x, cell_y, &player, true });

                for(const npc& n : npcs)
                {
                    if(&n != rider)
                    {
                        bool guide = n.spot >= world_npc_spot_count;
                        bool home = guide ? n.x == world_guide_spots[n.spot - world_npc_spot_count].x :
                                            &n == jogger || n.x == world_npc_spots[n.spot].x;
                        all.push_back({ character_name(n.character), n.x, n.y, &n.sprite, ! home });
                    }
                }

                int people = all.size();

                for(int i = 0; i < cats.size(); ++i)
                {
                    all.push_back({ cat_name(i), cats[i].x, cats[i].y, &cats[i].sprite, cats[i].move_left > 0 });
                }

                for(int a = 0; a < all.size(); ++a)
                {
                    for(int b = a + 1; b <= all.size(); ++b)
                    {
                        const char* why = nullptr;
                        bool pony = b == all.size();
                        bool cat_b = b >= people && ! pony;

                        if(pony)
                        {
                            why = pony_covers(all[a].x, all[a].y) ? "" : nullptr;
                        }
                        else if(all[a].x == all[b].x && all[a].y == all[b].y)
                        {
                            // (off the screen nobody sees it: the guides on their way home stop there)
                            auto off = [&](const bn::sprite_ptr& s) {
                                return bn::abs(s.x() - cam_x) > 126 || bn::abs(s.y() - cam_y) > 94;
                            };
                            why = off(*all[a].sprite) || off(*all[b].sprite) ? nullptr : "";
                        }
                        else if(a < people && cat_b && bn::abs(all[a].sprite->x() - all[b].sprite->x()) < 11 &&
                                bn::abs(all[a].sprite->y() + 8 - all[b].sprite->y()) < 8)
                        {
                            why = " (under the feet)";
                        }
                        else if(a < people && cat_b && ! all[b].walks && all[a].walks && same_text(audit_scene, "town") == false &&
                                all[a].x == all[b].x && all[a].y == all[b].y + 1)
                        {
                            why = " (half hidden)";
                        }

                        // Cheng or the ridden pony passing over a cat, its head or body too.
                        if(! why && cat_b && a < people && jogger && all[a].sprite == &jogger->sprite && jog.move_left > 0 &&
                           bn::abs(all[a].sprite->x() - all[b].sprite->x()) < 11 &&
                           bn::abs(all[b].sprite->y() - all[a].sprite->y() - 2) < 14)
                        {
                            why = " (passed over)";
                        }
                        else if(! why && pony && a >= people && rider && pony_way && ! pony_waiting &&
                                bn::abs(all[a].sprite->x() - pony_x) < 20 && bn::abs(all[a].sprite->y() - HORSE_Y) < 16)
                        {
                            why = " (passed over)";
                        }

                        unsigned char& count = audit_count[a][b - a - 1];
                        int limit = ! why || ! *why ? 2 : same_text(why, " (passed over)") ? 6 : 20;       // (a cell is shared for a frame as a cat turns back)

                        if(! why)
                        {
                            count = 0;
                        }
                        else if(count < 255 && ++count == limit)
                        {
                            SB_CHECK(false, "overlap ", all[a].name, " ", pony ? "pony" : all[b].name, " ", all[a].x, ",",
                                     all[a].y, " ", audit_scene, why);
                            SB_SHOT("overlap");
                        }
                    }
                }
            };
#endif

            // How far a scene moved the camera since the last frame (pan_camera()): the snowflakes are on the
            // screen, so they move the other way to stay put in the town.
            bn::fixed_point camera_moved;

            auto idle = [&](int frames) {
                for(int i = 0; i < frames; ++i)
                {
                    living_tick(town_live);
                    sort_people();
#ifdef SBT_MAP_SCENE_AUDIT
                    scene_audit();
#endif
                    animate_animals();
                    animate_extras();
                    bn::fixed sx = -camera_moved.x(), sy = -camera_moved.y();
                    camera_moved = bn::fixed_point();

                    if(heavy_snow)
                    {
                        snow.update(sx, sy + bn::fixed(0.5));
                        heavy_snow->update(sx, sy + bn::fixed(0.75));
                    }
                    else
                    {
                        snow.update(sx, sy);
                    }

                    update();
                }
            };

            // Moves the camera to look at (x, y) (kept inside the map, like place_camera()), for a scene.
            auto pan_camera = [&](int x, int y) {
                bn::fixed old_x = cam_x, old_y = cam_y;
                cam_x = bn::clamp(bn::fixed(x), bn::fixed(-HALF_MAP + 120), bn::fixed(HALF_MAP - 120));
                cam_y = bn::clamp(bn::fixed(y), bn::fixed(-HALF_MAP + 80), bn::fixed(HALF_MAP - 80));
                camera.set_position(cam_x, cam_y);
                camera_moved += bn::fixed_point(cam_x - old_x, cam_y - old_y);
            };

            // --- animals get out of a scene's way (decision 0075). Nobody in a scene stands on or walks through an animal, or
            // hides one behind them, and a scene never waits long for one: the cats (Easton too) trot off as the walk
            // starts, and wander back afterwards. (The pony is too big to move: people walk round it, guide_can_walk().)
            struct cell_set
            {
                unsigned rows[world_rows] = {};

                void add(int x, int y) { if(y >= 0 && y < world_rows) rows[y] |= 1u << x; }
                bool has(int x, int y) const { return y >= 0 && y < world_rows && (rows[y] >> x & 1); }
            };

            // Every cat on one of the `needed` cells, or right above one (half hidden behind whoever stands there), goes to
            // the nearest free cell that isn't. `now`: it's simply there already (as the map opens, or off the screen).
            auto make_way = [&](const cell_set& needed, bool now) {
                for(int i = 0; i < cats.size(); ++i)
                {
                    cat_state& cat = cats[i];
                    cat_way[i].length = 0;
                    cat_way[i].step = 0;

                    if(! needed.has(cat.x, cat.y) && ! needed.has(cat.x, cat.y + 1))
                    {
                        continue;
                    }

                    auto walkable = [&](int x, int y) {     // (past another cat if it has to)
                        return cat_fits(x, y, i, true) && ! (x == cell_x && y == cell_y);
                    };

                    cell_path path;
                    bool found = false;
                    int tries = 0;

                    // (level 1: hidden behind someone is fine if there's nowhere else)
                    for(int level = 0; level < 2 && ! found; ++level)
                    {
                        for(int away = 1; away <= 7 && ! found && tries < 12; ++away)
                        {
                            for(int k = 0; k < away * 4 && ! found; ++k)
                            {
                                // Round the diamond `away` cells from it.
                                int side = k / away, at = k % away;
                                int x = cat.x + (side == 0 ? away - at : side == 1 ? -at : side == 2 ? at - away : at);
                                int y = cat.y + (side == 0 ? at : side == 1 ? away - at : side == 2 ? -at : at - away);

                                if(x < 0 || x >= world_columns || y < 0 || y >= world_rows || needed.has(x, y) ||
                                   (level == 0 && (needed.has(x, y + 1) || npc_at(x, y + 1))) || ! walkable(x, y) || cat_at(x, y) >= 0)
                                {
                                    continue;
                                }

                                bool taken = false;     // another cat is on its way there

                                for(int other = 0; other < i; ++other)
                                {
                                    const auto& way = cat_way[other];
                                    taken = taken || (way.length && way.x[way.length - 1] == x && way.y[way.length - 1] == y);
                                }

                                if(! taken && ++tries <= 24)
                                {
                                    found = find_path(cat.x, cat.y, x, y, walkable, path) && path.length <= WAY_MAX;
                                }
                            }
                        }

                        tries = 12;
                    }

                    if(! found)
                    {
                        SB_EV("make way: no way out for ", cat_name(i), " at ", cat.x, ",", cat.y);
                        continue;
                    }

                    cat.goal_x = -1;
                    cat.pose = CAT_SIT;
                    SB_EV("make way: ", cat_name(i), " ", cat.x, ",", cat.y, " to ", path.x[path.length - 1], ",",
                          path.y[path.length - 1], now ? " now" : "");

                    if(i == easton)
                    {
                        easton_does = easton_job::NONE;
                    }

                    if(now)
                    {
                        cat.x = path.x[path.length - 1];
                        cat.y = path.y[path.length - 1];
                        cat.move_left = 0;
                        cat.butt_x = 0;
                        cat.butt_y = 0;
                        cat.timer = 60;
                        place_cat_sprite(cat, world_x(cat.x), world_y(cat.y) + 8);
                        continue;
                    }

                    cat_way[i].length = path.length;

                    for(int k = 0; k < path.length; ++k)
                    {
                        cat_way[i].x[k] = path.x[k];
                        cat_way[i].y[k] = path.y[k];
                    }
                }
            };

            auto cats_making_way = [&]() {
                for(int i = 0; i < cats.size(); ++i)
                {
                    if(cat_way[i].step < cat_way[i].length || (cat_way[i].length && cats[i].move_left > 0))
                    {
                        return true;
                    }
                }

                return false;
            };

            // Before a text box or menu freezes the map: a cat that's just hopping out from under your feet gets to finish.
            auto cats_clear_of_you = [&]() {
                for(int wait = 0; wait < CELL; ++wait)
                {
                    bool under = false;

                    for(const cat_state& cat : cats)
                    {
                        under = under || (cat.move_left > 0 && bn::abs(cat.sprite.x() - pos_x) < 14 &&
                                          bn::abs(cat.sprite.y() - 8 - pos_y) < 14);
                    }

                    if(! under)
                    {
                        return;
                    }

                    idle(1);
                }
            };

            // Walk up to the pony and press A.
            // Feed the pony a carrot (0: from the carrot bucket, decision 0052; it was an apple) or pat it (1). Its head
            // is on the side it faces (it faces left while it rests by Ella).
            auto feed_or_pat = [&](int choice) {
                int head_dx = horse.horizontal_flip() ? -8 : 8;
                int heart_dx = horse.horizontal_flip() ? -6 : 6;

                if(choice == 0)
                {
                    // The carrot flies from you to the pony's mouth ...
                    take_effect(63);

                    for(int i = 0; i <= 20; ++i)
                    {
                        bn::fixed k = bn::fixed(i) / 20;
                        effect.set_position(pos_x + (horse.x() + head_dx - pos_x) * k, pos_y - 8 + (horse.y() - 6 - pos_y + 8) * k - bn::fixed(18) * k * (1 - k) * 4);
                        idle(1);
                    }

                    // ... it crunches it (head up, then half down: chewing) ...
                    effect.set_visible(false);
                    sfx(bn::sound_items::sfx_catch);
                    SB_EV("living town: fed the pony a carrot");

                    for(int i = 0; i < 70; ++i)
                    {
                        horse_override = (i / 8) % 2 ? 2 : 0;
                        idle(1);
                    }

                    horse_override = 0;
                    // ... and a heart floats up.
                    take_effect(1);
                    sfx(bn::sound_items::sfx_confirm);

                    for(int i = 0; i < 45; ++i)
                    {
                        effect.set_position(horse.x() + heart_dx, horse.y() - 22 - i / 3);
                        idle(1);
                    }

                    effect.set_visible(false);
                    horse_override = -1;
                    message("Pony:", "Crunch crunch! Yum!", "She loves you! @");
                }
                else
                {
                    take_effect(1);
                    sfx(bn::sound_items::sfx_select);
                    horse_override = 0;

                    for(int i = 0; i < 40; ++i)
                    {
                        effect.set_position(horse.x() + heart_dx, horse.y() - 22 - i / 3);
                        idle(1);
                    }

                    effect.set_visible(false);
                    horse_override = -1;
                    message("Pony:", "Neigh! She nuzzles your hand.");
                }
            };

            auto face_player = [&](int d) {
                dir = d;
                player.set_tiles(player_item.tiles_item(), stand_frame(d));
                player.set_horizontal_flip(d == DIR_LEFT);
            };

            // You're Ella and the pony rests: you go round to its head (or its tail, if there's no way) and brush it.
            auto brush_pony = [&]() {
                int row = world_ride_lane_y;
                int west = (pony_x.integer() + HALF_MAP - 15) / CELL - 1, east = (pony_x.integer() + HALF_MAP + 15) / CELL + 1;
                auto can_walk = [&](int x, int y) { return ! blocked(x, y) && layout_at(x, y) != '~'; };
                cell_path path;

                if(cell_y != row)
                {
                    bool head_west = horse.horizontal_flip();

                    for(int tries = 0; tries < 2; ++tries, head_west = ! head_west)
                    {
                        int x = head_west ? west : east;

                        if(can_walk(x, row) && find_path(cell_x, cell_y, x, row, can_walk, path) && path.length <= 6)
                        {
                            break;
                        }

                        path.length = 0;
                    }
                }

                for(int k = 0; k < path.length; ++k)
                {
                    face_player(direction_towards(cell_x, cell_y, path.x[k], path.y[k]));
                    cell_x = path.x[k];
                    cell_y = path.y[k];
                    int base = stand_frame(dir);

                    for(int left = CELL - SCENE_SPEED; left >= 0; left -= SCENE_SPEED)
                    {
                        pos_x = world_x(cell_x) - (dir == DIR_LEFT ? -left : dir == DIR_RIGHT ? left : 0);
                        pos_y = world_y(cell_y) - (dir == DIR_UP ? -left : dir == DIR_DOWN ? left : 0);
                        player.set_position(pos_x, pos_y);
                        player.set_tiles(player_item.tiles_item(), left > 0 && left <= CELL / 2 + 4 ? base + 1 + (k & 1) : base);
                        sort_sprite(player, is_behind_something(pos_x, pos_y));
                        camera_moved += place_camera();
                        idle(1);
                    }
                }

                if(cell_y != row)
                {
                    message("The pony is too far away", "to brush from here.");
                    return;
                }

                // As when Ella does it on her own (pony_tick()): a stroke every 32 frames.
                bool right = cell_x * CELL + CELL / 2 - HALF_MAP < pony_x;
                int side = right ? 1 : -1;
                face_player(right ? DIR_RIGHT : DIR_LEFT);
                horse_override = 0;
                player.set_x(pos_x + side * 2);
                brush->set_horizontal_flip(! right);

                for(int i = 0; i < 160; ++i)
                {
                    bool reach = i % 32 >= 8 && i % 32 < 24;
                    player.set_tiles(player_item.tiles_item(), ELLA_GROOM_FRAME + (reach ? 1 : 0));
                    brush->set_visible(true);
                    brush->set_position(player.x() + side * (14 + (reach ? 1 : 0)), player.y() + 6 + (reach ? 1 : 0));

                    if(i == 96)
                    {
                        take_effect(1);
                        sfx(bn::sound_items::sfx_confirm);
                    }

                    if(i >= 96)
                    {
                        effect.set_position(horse.x() + (horse.horizontal_flip() ? -6 : 6), horse.y() - 22 - (i - 96) / 4);
                    }

                    idle(1);
                }

                effect.set_visible(false);
                brush->set_visible(false);
                brush->set_horizontal_flip(false);
                horse_override = -1;
                player.set_x(pos_x);
                face_player(dir);
                SB_EV("living town: Ella brushes the pony");
                const char* const* line = brush_lines[g_brush_turn++ % 3];
                message(line[0], line[1]);
            };

            // Playing as Cherry (decision 0091), the last thing in a talk is their hat: she gives them a Santa hat, or takes
            // off the one they wear. Saved, and they wear it everywhere (character_sprite()). `frame`: how they stand now.
            // Not when the talk leads off the map (the ending).
            auto cherry_hat = [&](npc& n, int frame) {
                if(player_character() != chr::CHERRY || next != action::NONE)
                {
                    return;
                }

                constexpr const char* thanks[][2] = {       // (sb::chr order)
                    { "A Santa hat? Quick, someone", "take a photo of ME for once!" },
                    { "New gear! Plus ten warmth,", "plus a hundred style!" },
                    { "Warm ears! Now I can fish", "all day long!" },
                    { "I feel faster already! Is", "this a ping pong hat?" },
                    { "", "" },                             // (Cherry: never asked)
                    { "So soft! Pepper and Begonia", "will want to nap in it!" },
                    { "Will it stay on when I run?", "Let's find out!" },
                    { "I love it! Do you have one", "for the pony too?" },
                    { "Cool! Now I look like Santa!", "My snowman will be jealous!" },
                    { "It's perfect for riding!", "Giddy up! Ho ho ho!" },
                };
                static_assert(sizeof(thanks) / sizeof(thanks[0]) == character_count);
                constexpr bn::string_view give_items[] = { "Yes!", "Not now" };
                constexpr bn::string_view take_items[] = { "Leave it on", "Take it off" };  // (a quick A leaves it on)
                const char* name = character_name(n.character);
                bool worn = progress::santa_hat_on(n.character);
                bn::string<32> question(worn ? "Take off " : "Give ");
                question.append(name);
                question.append(worn ? "'s Santa hat?" : " a Santa hat?");
                bool yes = worn ? ask(question, "It looks so festive!", "", take_items, 0) == 1 :
                                  progress::santa_hat_given(n.character) ?
                                  ask(question, "You kept it safe for them.", "Back on it goes?", give_items, 1) == 0 :
                                  ask(question, "You knitted one for them,", "just like yours!", give_items, 1) == 0;
                SB_EV("Cherry's hats: ", name, worn ? " take off " : " give ", yes ? "yes" : "no");

                if(! yes)
                {
                    return;
                }

                if(worn)
                {
                    progress::set_santa_hat_on(n.character, false);
                }
                else
                {
                    progress::give_santa_hat(n.character);
                }

                const bn::sprite_item& item = character_sprite(n.character);
                bn::sprite_palette_ptr palette = n.sprite.palette();
                palette.set_colors(item.palette_item());        // in place: no new palette
                n.sprite.set_tiles(item.tiles_item(), frame);
                sfx(bn::sound_items::sfx_confirm);
                bn::string<24> who_line(name);
                who_line.append(":");
                message(who_line, worn ? "Okay! Keep it safe for me." : thanks[n.character][0],
                        worn ? "My hair needs some air!" : thanks[n.character][1]);
            };

            auto talk_to_horse = [&]() {
                clear_info();

                if(player_character() == chr::ELLA && pony_way == 0)
                {
                    sfx(bn::sound_items::sfx_select);
                    constexpr bn::string_view brush_items[] = { "Brush the pony", "Feed a carrot", "Pat the pony",
                                                                "Talk to Alyssa" };
                    int pick = menu(13, 1, brush_items, 0, true);

                    if(pick == 0)
                    {
                        brush_pony();
                    }
                    else if(pick == 1 || pick == 2)
                    {
                        feed_or_pat(pick - 1);
                    }

                    if(pick != 3)
                    {
                        return;
                    }
                }

                // Resting (decision 0052): you can feed it a carrot even with Alyssa on it, or talk to her.
                bool resting = pony_way == 0;
                bn::string<24> talk_item("Talk to ");

                if(rider)
                {
                    talk_item.append(character_name(rider->character));
                }

                if(rider && resting && player_character() != chr::ELLA)
                {
                    sfx(bn::sound_items::sfx_select);
                    const bn::string_view rest_items[] = { "Feed a carrot", "Pat the pony", talk_item };
                    int pick = menu(13, 1, rest_items, 0, true);

                    if(pick < 0)
                    {
                        return;
                    }

                    if(pick < 2)
                    {
                        feed_or_pat(pick);
                        return;
                    }
                }

                if(rider)
                {
                    // Alyssa (or whoever rides) is on it: the pony stops (landing a hop) and she talks.
                    pony_stopped = true;
                    pony_tick(false);
                    rider->sprite.set_tiles(character_sprite(rider->character).tiles_item(), FRAME_SIDE_SIT);
                    rider->sprite.set_horizontal_flip(pony_x > player.x());
                    SB_EV("living town: talked to the rider ", character_name(rider->character));
                    say_tip(rider->character, say_own_line(rider->character));
                    cherry_hat(*rider, FRAME_SIDE_SIT);
                    rider->sprite.set_horizontal_flip(pony_way < 0);
                    pony_stopped = false;
                    return;
                }

                sfx(bn::sound_items::sfx_select);
                constexpr bn::string_view items[] = { "Feed a carrot", "Pat the pony", "Never mind" };
                int choice = menu(15, 1, items, 0, true);

                if(choice == 0 || choice == 1)
                {
                    feed_or_pat(choice);
                }
            };

            // --- Adam and Charly: scripted walks, speech boxes, the intro, handovers and hints.
            auto face_guide = [&](npc& n, int d) {
                n.sprite.set_tiles(character_sprite(n.character).tiles_item(), stand_frame(d));
                n.sprite.set_horizontal_flip(d == DIR_LEFT);
            };

            auto put_guide = [&](npc& n, int x, int y) {
                n.x = x;
                n.y = y;
                cell_set needed;
                needed.add(x, y);
                make_way(needed, true);
                n.sprite.set_position(world_x(x), world_y(y));
                sort_sprite(n.sprite, is_behind_something(n.sprite.x(), n.sprite.y()));
                sort_people();
            };

            auto at_spot = [&](int g) {
                return guides[g]->x == world_guide_spots[g].x && guides[g]->y == world_guide_spots[g].y;
            };

            // Where a guide may walk: not solid, not the ice, not you, not the pony, not one of the townsfolk (the other
            // guide is fine: they walk at the same time). A cat is no reason not to: it makes way.
            auto guide_can_walk = [&](int x, int y) {
                char c = layout_at(x, y);

                if(solid_tile(c) || c == '~' || (x == cell_x && y == cell_y) || pony_covers(x, y))
                {
                    return false;
                }

                npc* other = npc_at(x, y);
                return ! other || other->spot >= world_npc_spot_count;
            };

            // Walks the guides along their paths side by side (SCENE_SPEED),
            // with walk frames. Like the player, a guide's x/y move to the next cell as the step starts (so the
            // cell is taken), and they're sorted against the top layer every frame. They end up facing the way
            // they walked.
            // With `stop_off_screen`, a guide stops as soon as they've walked off the screen.
            // walk_npcs() walks any two people that way (nullptr: nobody); the igloo's fisher uses it too. Cheng has
            // his running legs on.
            // The cats get out of the way (make_way()).
            auto walk_npcs = [&](npc* const (&who)[2], const cell_path (&paths)[2], bool stop_off_screen) {
                int step[2] = { 0, 0 };
                int left[2] = { 0, 0 };
                int walk_dir[2] = { DIR_DOWN, DIR_DOWN };
                int walk_wait[2] = { 0, 0 };
                int cat_wait = 0;

                auto seen = [&](int x, int y) {
                    return ! stop_off_screen || (bn::abs(world_x(x) - cam_x) < 144 && bn::abs(world_y(y) - cam_y) < 112);
                };

                {
                    cell_set needed;
                    needed.add(cell_x, cell_y);

                    for(int g = 0; g < 2; ++g)
                    {
                        if(who[g])
                        {
                            needed.add(who[g]->x, who[g]->y);
                        }

                        for(int k = 0; who[g] && k < paths[g].length; ++k)
                        {
                            if(seen(paths[g].x[k], paths[g].y[k]))
                            {
                                needed.add(paths[g].x[k], paths[g].y[k]);
                            }
                        }
                    }

                    make_way(needed, false);
                }

                while(true)
                {
                    bool moving = false;

                    for(int g = 0; g < 2; ++g)
                    {
                        npc* n = who[g];

                        if(! n)
                        {
                            continue;
                        }

                        auto is_off_screen = [&](const npc& m) {
                            return bn::abs(m.sprite.x() - cam_x) > 128 || bn::abs(m.sprite.y() - cam_y) > 96;
                        };

                        bool off_screen = is_off_screen(*n);

                        if(left[g] == 0 && step[g] < paths[g].length && ! (stop_off_screen && off_screen))
                        {
                            int nx = paths[g].x[step[g]];
                            int ny = paths[g].y[step[g]];

                            // The other one's there (both ways home go the same way): one behind the other, not both on
                            // one cell. (Not for ever: they could be walking towards each other.)
                            npc* other = who[1 - g];

                            if(other && other->x == nx && other->y == ny && step[1 - g] < paths[1 - g].length &&
                               ! (stop_off_screen && is_off_screen(*other)) && ++walk_wait[g] < 2 * CELL)
                            {
                                moving = true;
                                continue;
                            }

                            walk_wait[g] = 0;

                            if(cat_in_way(nx, ny))
                            {
                                moving = true;

                                if(++cat_wait < 90)
                                {
                                    continue;       // (after you, kitty)
                                }

                                cell_set needed;    // (it can't get out: it's simply somewhere else)
                                needed.add(nx, ny);
                                needed.add(n->x, n->y);
                                make_way(needed, true);
                            }
                            walk_dir[g] = direction_towards(n->x, n->y, nx, ny);
                            n->x = nx;
                            n->y = ny;
                            left[g] = CELL;
                            ++step[g];
                        }

                        if(left[g] > 0)
                        {
                            moving = true;
                            left[g] -= SCENE_SPEED;
                            int d = walk_dir[g];
                            int dx = d == DIR_LEFT ? -1 : d == DIR_RIGHT ? 1 : 0;
                            int dy = d == DIR_UP ? -1 : d == DIR_DOWN ? 1 : 0;
                            n->sprite.set_position(world_x(n->x) - dx * left[g], world_y(n->y) - dy * left[g]);
                            int frame = stand_frame(d);

                            if(left[g] > 0 && left[g] <= CELL / 2 + 4)
                            {
                                frame += 1 + (step[g] & 1);
                            }

                            if(n == jogger)
                            {
                                frame = CHENG_RUN_FRAME + (d == DIR_DOWN ? 0 : d == DIR_UP ? 2 : 4) + (frame_count() / 5) % 2;
                            }

                            n->sprite.set_tiles(character_sprite(n->character).tiles_item(), frame);
                            n->sprite.set_horizontal_flip(d == DIR_LEFT);
                            sort_sprite(n->sprite, is_behind_something(n->sprite.x(), n->sprite.y()));
                        }
                    }

                    if(! moving && (! cats_making_way() || ++cat_wait > 180))
                    {
                        return;     // (the cats too: a text box would freeze them halfway)
                    }

                    idle(1);
                }
            };

            auto walk_guides = [&](const cell_path (&paths)[2], bool stop_off_screen) {
                walk_npcs(guides, paths, stop_off_screen);
            };

            // A free cell next to the player for each guide (Adam on the left and Charly on the right if they
            // can). tx[g] = -1: no cell (or no such guide). Returns false if neither got one.
            auto cells_beside_player = [&](int (&tx)[2], int (&ty)[2]) {
                constexpr int order[2][4] = { { DIR_LEFT, DIR_DOWN, DIR_UP, DIR_RIGHT },
                                              { DIR_RIGHT, DIR_DOWN, DIR_UP, DIR_LEFT } };
                bool any = false;

                for(int g = 0; g < 2; ++g)
                {
                    tx[g] = -1;
                    ty[g] = -1;

                    if(! guides[g])
                    {
                        continue;
                    }

                    for(int d : order[g])
                    {
                        int x = cell_x + (d == DIR_LEFT ? -1 : d == DIR_RIGHT ? 1 : 0);
                        int y = cell_y + (d == DIR_UP ? -1 : d == DIR_DOWN ? 1 : 0);
                        npc* there = npc_at(x, y);

                        if(guide_can_walk(x, y) && (! there || there == guides[g]) && ! (g == 1 && x == tx[0] && y == ty[0]))
                        {
                            tx[g] = x;
                            ty[g] = y;
                            any = true;
                            break;
                        }
                    }
                }

                return any;
            };

            // Back to their spots by the tree. From far away (a handover at a doormat across town) they walk that
            // way until they're off the screen, and then simply are back at the tree.
            auto guides_go_home = [&]() {
                cell_path paths[2];

                for(int g = 0; g < 2; ++g)
                {
                    if(guides[g] && ! at_spot(g))
                    {
                        find_path(guides[g]->x, guides[g]->y, world_guide_spots[g].x, world_guide_spots[g].y,
                                  guide_can_walk, paths[g]);
                    }
                }

                walk_guides(paths, true);

                for(int g = 0; g < 2; ++g)
                {
                    if(guides[g])
                    {
                        put_guide(*guides[g], world_guide_spots[g].x, world_guide_spots[g].y);
                        face_guide(*guides[g], DIR_DOWN);
                    }
                }
            };

            // "Adam:" (or the other guide's name when Adam is you).
            auto guide_label = [&](int g) {
                npc* n = guides[g] ? guides[g] : guides[1 - g];
                bn::string<16> name(n ? character_name(n->character) : guide_names[g]);
                name.append(":");
                return name;
            };

            // A speech box from guide g; the guide and the player turn to each other.
            auto say = [&](int g, const bn::string_view& line1, const bn::string_view& line2) {
                if(npc* n = guides[g] ? guides[g] : guides[1 - g])
                {
                    face_guide(*n, direction_towards(n->x, n->y, cell_x, cell_y));
                    face_player(direction_towards(cell_x, cell_y, n->x, n->y));
                }

                message(guide_label(g), line1, line2);
            };

            // The intro's lines, the first with the player's name in front ("Hi Ella! Welcome to").
            auto tell_intro = [&]() {
                for(const guide_line& line : intro_lines)
                {
                    if(&line == intro_lines)
                    {
                        bn::string<48> hello("Hi ");
                        hello.append(character_name(player_character()));
                        hello.append("! ");
                        hello.append(line.line1);
                        say(line.guide, hello, line.line2);
                    }
                    else
                    {
                        say(line.guide, line.line1, line.line2);
                    }
                }
            };

            // The first visit of a save: the guides walk up to you, explain the ornaments and walk back.
            auto intro = [&]() {
                AUDIT_SCENE("intro")
                idle(30);           // (a moment with the "!" over them)
                scripted = true;
                sfx(bn::sound_items::sfx_select);
                int tx[2], ty[2];
                cell_path paths[2];

                if(cells_beside_player(tx, ty))
                {
                    for(int g = 0; g < 2; ++g)
                    {
                        if(tx[g] >= 0 && ! find_path(guides[g]->x, guides[g]->y, tx[g], ty[g], guide_can_walk, paths[g]))
                        {
                            put_guide(*guides[g], tx[g], ty[g]);
                        }
                    }

                    walk_guides(paths, false);
                }

                idle(8);
#ifdef SB_DEV
                if(g_dev_scenario == dev::scenario::INTRO)
                {
                    SB_SHOT("scenario_intro");      // (taken on the first speech box's frame)
                    g_dev_scenario = dev::scenario::NONE;
                }
#endif
                tell_intro();
                guides_go_home();
                face_player(DIR_DOWN);
                progress::set_intro_seen();
                g_hint_key = progress_key();
                update_news();
                scripted = false;
            };

            // "3 presents are still lost." / "1 present is still lost." Only how many, never where (Adam's rule).
            auto presents_left_text = []() {
                int left = progress::presents_left();
                bn::string<48> text(to_text(left));
                text.append(left == 1 ? " present is still lost." : " presents are still lost.");
                return text;
            };

            // Every ornament is Gold, but there are presents left to find (guide g starts).
            auto nearly_done = [&](int g) {
                say(g, "All 7 ornaments are Gold!", "Our tree is nearly done!");
                say(1 - g, presents_left_text(), progress::presents_left() == 1 ? "Find it and the star goes up!" :
                                                                                  "Find them and the star goes up!");
            };

            // "Wow, you earned the Silver ornament for Snow Dash!": the ornament rises over your head with a
            // jingle, then flies to its hook on the tree. Repeats for every game with a new ornament (only the
            // best new tier: earned keeps the best one), each time with what just opened and the next goal.
            auto hand_over = [&]() {
                int first = 0;

                for(int game_id = progress::pending_handover_game(); game_id >= 0;
                    game_id = progress::pending_handover_game())
                {
                    int old_tier = progress::awarded_tier(game_id);
                    int tier = progress::earned_tier(game_id);
                    const char* title = game(game_id).title;
                    bn::string<48> line1("Wow, you earned the ");
                    line1.append(progress::tier_name(tier));
                    bn::string<48> line2("ornament for ");
                    line2.append(title);
                    line2.append("!");
                    say(first, line1, line2);

                    // The ornament rises over your head, like a found treasure ...
                    bn::sprite_ptr prize = bn::sprite_items::world_ornaments.create_sprite(
                                pos_x, pos_y - 8, game_id * 3 + tier - 1);
                    prize.set_camera(camera);
                    prize.set_bg_priority(1);
                    prize.set_z_order(-1);
                    player.set_tiles(player_item.tiles_item(), FRAME_CHEER);
                    player.set_horizontal_flip(false);
                    play_jingle(bn::music_items::jingle_record);

                    for(int i = 0; i <= 28; ++i)
                    {
                        prize.set_position(pos_x, pos_y - 8 - i);
                        idle(1);
                    }

                    // It twinkles while the jingle plays.
                    sfx(bn::sound_items::sfx_record);
                    bn::sprite_ptr twinkle = bn::sprite_items::world_ornaments.create_sprite(0, 0, 23);
                    twinkle.set_camera(camera);
                    twinkle.set_bg_priority(1);
                    twinkle.set_z_order(-1);
                    constexpr int twinkle_x[4] = { 7, -7, 6, -5 };
                    constexpr int twinkle_y[4] = { -6, -2, 5, -8 };

                    for(int i = 0; i < 64; ++i)
                    {
                        int t = (i / 16) % 4;
                        twinkle.set_visible(i % 16 < 9);
                        twinkle.set_position(prize.x() + twinkle_x[t], prize.y() + twinkle_y[t]);
                        idle(1);
                    }

                    twinkle.set_visible(false);
                    say(1 - first, "Here it is! We'll hang it", "on the tree right away!");

                    // ... and flies to its hook on the tree. When the tree is off the screen (a handover at a
                    // doormat across town) the camera follows it there, shows it landing with a twinkle and pans
                    // back to you (about 2 s; A or B skips to the end). Whole pixels, in ints (bn::fixed products
                    // lose precision), so the town scrolls smoothly.
                    int from_x = prize.x().right_shift_integer();
                    int from_y = prize.y().right_shift_integer();
                    int hook_x = world_tree_hooks[game_id].x - HALF_MAP;
                    int hook_y = world_tree_hooks[game_id].y - HALF_MAP;
                    int home_x = cam_x.right_shift_integer();
                    int home_y = cam_y.right_shift_integer();
                    bool pan = bn::abs(hook_x - home_x) > 104 || bn::abs(hook_y - home_y) > 64;
                    int flight = pan ? bn::min(56, 32 + (bn::abs(hook_x - from_x) + bn::abs(hook_y - from_y)) / 10) : 32;
                    bool skip = false;
                    bool armed = false;     // (the A that closed the last speech box doesn't count)

                    // 0..1000 -> 0..1000, slow at both ends.
                    auto ease = [](int t) { return t * t / 1000 * (3000 - 2 * t) / 1000; };
                    auto skip_pressed = [&]() {
                        skip = skip || (pan && armed && (bn::keypad::a_pressed() || bn::keypad::b_pressed())
                                        // (dev ROM: a handover scenario's flight can't be skipped, so its
                                        // SHOT always shows the ornament landing on the tree)
                                        SB_DEV_ONLY(&& g_dev_scenario == dev::scenario::NONE));
                        return skip;
                    };

                    sfx(bn::sound_items::sfx_whoosh);

                    for(int i = 1; i <= flight && ! skip_pressed(); ++i)
                    {
                        int t = i * 1000 / flight;
                        int e = pan ? ease(t) : t;
                        prize.set_position(from_x + (hook_x - from_x) * e / 1000,
                                           from_y + (hook_y - from_y) * e / 1000 - 128 * t / 1000 * (1000 - t) / 1000);

                        if(pan)
                        {
                            pan_camera(home_x + (hook_x - home_x) * e / 1000, home_y + (hook_y - home_y) * e / 1000);
                        }

                        idle(1);
                        armed = true;
                    }

                    prize.set_position(hook_x, hook_y);
                    progress::mark_awarded(game_id);
                    hang_ornaments();
                    prize.set_visible(false);       // (the one hanging on the tree takes over)
                    sfx(bn::sound_items::sfx_confirm);
#ifdef SB_DEV
                    // A handover scenario's key moment: the ornament is on the tree (and on screen).
                    ++g_dev_handovers;

                    if(g_dev_scenario != dev::scenario::NONE)
                    {
                        SB_SHOT(scenario_shot_name(g_dev_scenario, g_dev_scenario == dev::scenario::LAST_GOLD ?
                                                                    "_handover" : ""));
                    }
#endif

                    if(pan)
                    {
                        for(int i = 0; i < 32 && ! skip_pressed(); ++i)
                        {
                            int t = (i / 8) % 4;
                            twinkle.set_visible(i % 8 < 5);
                            twinkle.set_position(hook_x + twinkle_x[t], hook_y + twinkle_y[t]);
                            idle(1);
                        }

                        twinkle.set_visible(false);
                        int from_cam_x = cam_x.right_shift_integer();
                        int from_cam_y = cam_y.right_shift_integer();

                        for(int i = 1; i <= 32 && ! skip_pressed(); ++i)
                        {
                            int e = ease(i * 1000 / 32);
                            pan_camera(from_cam_x + (home_x - from_cam_x) * e / 1000,
                                       from_cam_y + (home_y - from_cam_y) * e / 1000);
                            idle(1);
                        }

                        pan_camera(home_x, home_y);
                    }

                    idle(10);

                    if(tier == progress::TIER_GOLD)
                    {
                        bn::string<48> done(title);
                        done.append("! Amazing!");
                        say(first, "That's Gold! You mastered", done);

                        if(const char* mode = progress::gold_opens(game_id))
                        {
                            bn::string<48> opened(mode);
                            opened.append(" is open now!");
                            say(first, opened, "Go and set a high score!");
                        }
                    }
                    else
                    {
                        bn::string<48> opened;

                        if(progress::goal_by_score(game_id))
                        {
                            opened = "Next goal for ";
                            opened.append(title);
                            opened.append(":");
                        }
                        else if(old_tier < progress::TIER_BRONZE && tier >= progress::TIER_SILVER)
                        {
                            opened = "Medium and Hard are open!";
                        }
                        else if(old_tier < progress::TIER_BRONZE)
                        {
                            opened = "Medium is open now! Next:";
                        }
                        else
                        {
                            opened = "Hard is open now! Next:";
                        }

                        say(first, opened, progress::next_goal_text(game_id));
                    }

                    first = 1 - first;
                }

                // The last Gold, but presents are still missing: no star yet.
                if(progress::all_gold() && ! progress::ending_seen() && progress::presents_left() > 0)
                {
                    nearly_done(first);
                }

                // Each handover said what just opened, so that's not news any more: no "!" over the guides for it
                // (update_news()) and no "Medium is open now in ..." again in their next hint (give_hint()).
                g_hint_key = progress_key();
                play_music(bn::music_items::map_song);
            };

            // The game to suggest: the one with the fewest ornaments (taking turns between equal ones).
            // next_turn = a guide's hint (says it out loud, the next hint suggests the next equal game);
            // otherwise (the ornament screen) the game the guides suggested last, while it's still a good pick.
            auto suggested_game = [&](bool next_turn) {
                int lowest = progress::TIER_GOLD;

                for(int g = 0; g < GAME_COUNT; ++g)
                {
                    lowest = bn::min(lowest, progress::earned_tier(g));
                }

                if(! next_turn && g_hint_game >= 0 && progress::earned_tier(g_hint_game) == lowest)
                {
                    return g_hint_game;
                }

                int candidates = 0;

                for(int g = 0; g < GAME_COUNT; ++g)
                {
                    candidates += progress::earned_tier(g) == lowest;
                }

                int pick = g_hint_turn % candidates;

                if(next_turn)
                {
                    ++g_hint_turn;
                }

                for(int g = 0; g < GAME_COUNT; ++g)
                {
                    if(progress::earned_tier(g) == lowest && pick-- == 0)
                    {
                        return g;
                    }
                }

                return 0;
            };

            // After the fishing Gold, until the player has the King bait: the guides send them to the igloo's fisher.
            auto tell_igloo_news = [&](int g) {
                int fisher = npc_role_filler(npc_role::IGLOO_FISHER, player_character());

                if(fisher >= 0 && progress::earned_tier(GAME_FISHING) >= progress::TIER_GOLD &&
                   ! progress::has_king_bait())
                {
                    bn::string<48> line1(character_name(fisher));
                    line1.append(" has something for");
                    say(g, line1, "you, at the igloo by the pond!");
                }
            };

            // Talking to a guide when there's nothing to hand over: a hint for what to do next.
            auto give_hint = [&](int g) {
                int other = 1 - g;
                int total = 0;

                for(int gi = 0; gi < GAME_COUNT; ++gi)
                {
                    total += progress::earned_tier(gi);
                }

                if(total == 0)
                {
                    constexpr const char* none_yet[][2] = {
                        { "No ornaments yet? Easy fix:", "go and play some games!" },
                        { "No ornaments yet? Pick any", "game. They're all fun!" },
                        { "Your first ornament is the", "best one. Go and get it!" },
                        { "The tree's all ready for", "your first ornament!" },
                    };
                    static int last_none = -1;
                    const char* const* line = none_yet[pick_line(4, last_none)];
                    say(g, line[0], line[1]);
                    say(other, "Try Jingle Flap at the Roost,", "or Snow Dash on the mountain!");
                }
                else if(progress::all_gold())
                {
                    nearly_done(g);     // (with every present found too, it's the ending: progress::ending_due())
                }
                else
                {
                    // A level that opened since you last talked to us ...
                    bool told = false;

                    for(int gi = 0; gi < GAME_COUNT && g_hint_key >= 0 && ! told; ++gi)
                    {
                        int before = (g_hint_key >> (gi * 2)) & 3;
                        int now = progress::earned_tier(gi);

                        if(! progress::goal_by_score(gi) && now > before && now < progress::TIER_GOLD)
                        {
                            bn::string<48> line1(now == progress::TIER_SILVER ?
                                                 (before == progress::TIER_NONE ? "Medium and Hard are open in" : "Hard is open now in") :
                                                 "Medium is open now in");
                            bn::string<48> line2(game(gi).title);
                            line2.append(". Go for it!");
                            say(g, line1, line2);
                            told = true;
                        }
                    }

                    // ... and the game with the fewest ornaments, its next goal and where it is.
                    int pick = suggested_game(true);
                    g_hint_game = pick;
                    bn::string<48> line1("Try ");
                    line1.append(game(pick).title);
                    line1.append(" next!");
                    say(told ? other : g, line1, progress::next_goal_text(pick));
                    bn::string<48> where(pick == GAME_SLED ? "It's on " : "It's at the ");      // ("on Cascade Mountain")
                    where.append(game(pick).place);
                    where.append("!");
                    constexpr const char* cheers[] = { "We know you can do it!", "You've got this!", "Have fun out there!",
                                                       "Come tell us how it goes!" };
                    static int last_cheer = -1;
                    say(told ? g : other, where, cheers[pick_line(4, last_cheer)]);

                    // (A box of its own: next to "It's at the ..." it sounded as if the presents were there.)
                    if(progress::presents_left() > 0)
                    {
                        bn::string<48> lost("And ");
                        lost.append(presents_left_text());
                        say(told ? other : g, lost, "Keep your eyes open!");
                    }
                }

                // (No "Thanks! / Explain again" menu after the hint any more: the talk just ends.)
                tell_igloo_news(other);
                SB_EV("hint done");
            };

            // --- after the ending: talking to a guide gives a greeting and a menu (see postgame_talk below).

            // "How am I doing?": the presents, the most played game and one game's record (a different
            // game each time), each with a playful line from the other guide.
            auto tell_stats = [&](int g) {
                int other = 1 - g;

                // The presents.
                int found = progress::presents_found_count();
                int left = progress::presents_left();

                if(left == 0)
                {
                    bn::string<48> all("All ");
                    all.append(to_text(progress::PRESENT_COUNT));
                    all.append(" presents found!");
                    constexpr const char* praise[] = { "You're a present detective!", "You saved Christmas!", "One for everybody!" };
                    static int last_praise = -1;
                    say(g, all, praise[pick_line(3, last_praise)]);
                }
                else
                {
                    bn::string<48> line1("Presents: ");
                    line1.append(to_text(found));
                    line1.append(" of ");
                    line1.append(to_text(progress::PRESENT_COUNT));
                    line1.append(" found.");
                    bn::string<48> line2("Can you find ");      // (a save that saw the ending before v0.7)

                    if(found == 0 || left == 1)
                    {
                        line2.append(found == 0 ? "them all?" : "the last one?");
                    }
                    else
                    {
                        line2.append("the other ");
                        line2.append(to_text(left));
                        line2.append("?");
                    }

                    say(g, line1, line2);
                }

                // The King of the Pond, once anyone has caught him: who did (the plaque's catcher, the first). The count is
                // everyone's together (progress::king_caught_count()), so it gets a sentence of its own (decision 0110).
                if(int caught = progress::king_caught_count(); caught > 0)
                {
                    int catcher = progress::king_trophy_catcher();
                    const npc* teller = guides[other] ? guides[other] : guides[g];      // (as say() picks)
                    bn::string<48> line1(catcher < 0 || catcher == player_character() ? "You" :
                                         teller && catcher == teller->character ? "I" : character_name(catcher));

                    if(caught == 1)
                    {
                        line1.append(" caught the King of");
                        say(other, line1, "the Pond!");
                    }
                    else
                    {
                        bn::string<48> line2("Caught ");
                        line2.append(to_text(caught));
                        line2.append(" times so far!");
                        line1.append(" caught the King first!");
                        say(other, line1, line2);
                    }
                }

                // The most played game (sb::count_play: one per visit through its door).
                constexpr const char* favourite_lines[GAME_COUNT] = {
                    "The reindeer love you!",           // Jingle Flap
                    "Bo is so proud.",                  // Ping Pong
                    "How's your butt?",                 // Snow Dash
                    "Sweet! Right up to the stars!",           // Gingerbread Jump
                    "You smell like it.",               // Ice Fishing
                    "The pony says thank you!",         // Winter Derby
                    "You need help.",                   // Snow Fort
                };

                if(int most = most_played_game(); most >= 0)
                {
                    bn::string<48> line1("Most played: ");
                    line1.append(game(most).title);
                    line1.append("!");
                    say(other, line1, favourite_lines[most]);
                }
                else
                {
                    say(other, "Which game is your favorite?", "Play some more and we'll see!");
                }

                // One game's record, a different one each time (the next game that has one).
                int pick = -1;
                bn::string<40> record;

                for(int i = 0; i < GAME_COUNT && pick < 0; ++i)
                {
                    int gi = (g_stats_turn + i) % GAME_COUNT;
                    record = record_summary(gi, false);     // (Ice Fishing: no level name, see record_summary)

                    if(! record.empty())
                    {
                        pick = gi;
                    }
                }

                if(pick < 0)
                {
                    say(g, "No high scores yet? Go and", "set some! Every game is open.");
                    return;
                }

                g_stats_turn = pick + 1;
                bn::string<48> line1(game(pick).title);
                line1.append(" record:");
                bn::string<48> line2(record);
                line2.append("!");
                say(g, line1, line2);

                // Is it yours? ("... by Ella": the record text ends with the holder's name.)
                bn::string_view me(character_name(player_character()));
                bool mine = record.size() > me.size() + 1 &&
                            bn::string_view(record).substr(record.size() - me.size()) == me &&
                            record[record.size() - me.size() - 1] == ' ';
                constexpr const char* mine_lines[6][2] = {
                    { "That's YOU! Show-off!", "Ha ha, just kidding. Wow!" },
                    { "Nice! But can you beat", "your own record?" },
                    { "Look at that! Nobody in the", "park can catch you now!" },
                    { "That's you! Go tell", "everyone in the park!" },
                    { "Wow, that's yours!", "Can you teach us?" },
                    { "We tried to beat it.", "We really did." },
                };
                constexpr const char* other_lines[6][2] = {
                    { "Ooh, beat that and the", "record is yours!" },
                    { "Think you can do better?", "We think you can!" },
                    { "That one's tough! Bet you", "can still beat it." },
                    { "Your name would look", "great up there!" },
                    { "Go for it! We won't", "tell them you're coming." },
                    { "We're rooting for you!", "Don't tell them, though." },
                };
                static int last_mine = -1, last_other = -1;
                const char* const* reply = mine ? mine_lines[pick_line(6, last_mine)] : other_lines[pick_line(6, last_other)];
                say(other, reply[0], reply[1]);
            };

            // Talking to a guide after the ending (nothing to hand over): a greeting, then "How am I doing?"
            // (tell_stats), "Watch the ending again" (the map closes and the ending plays, star and credits
            // included) or "Thanks!".
            auto postgame_talk = [&](int g) {
                int other = 1 - g;
                constexpr const char* greetings[6][2] = {
                    { "Hi again! The tree still looks", "amazing, all thanks to you!" },
                    { "Merry Christmas!", "" },
                    { "Thanks for playing our game!", "We hope you liked it!" },
                    { "Best tree we've ever had,", "and it's because of you!" },
                    { "Good to see you again!", "What are you playing today?" },
                    { "Look at that star!", "You did that!" },
                };
                const char* const* greeting = greetings[g_postgame_turn % 6];
                ++g_postgame_turn;
                say(g, greeting[0], greeting[1]);
                tell_igloo_news(other);

                constexpr bn::string_view items[] = { "How am I doing?", "Watch the ending again", "Thanks!" };
                int choice = menu(15, 1, items, 0, true);
                SB_EV("postgame talk ", choice);

                if(choice == 0)
                {
                    tell_stats(g);
                }
                else if(choice == 1)
                {
                    constexpr const char* again[][2] = {
                        { "Again? Okay! Everyone, back", "to the tree for the photo!" },
                        { "That's our favorite part!", "Everyone, to the tree!" },
                        { "Photo time again!", "Everybody say cheese!" },
                        { "Okay! Quick, everyone,", "fix your hair!" },
                    };
                    static int last_again = -1;
                    const char* const* line = again[pick_line(4, last_again)];
                    say(other, line[0], line[1]);
                    next = action::ENDING;
                }
            };

            // Press A facing Adam or Charly.
            auto talk_to_guide = [&](npc& n) {
                int g = n.spot - world_npc_spot_count;
                int old_dir = dir;
                scripted = true;
                animate_extras();       // (hides the "!": the speech boxes don't animate the map)

                if(progress::pending_handover_game() >= 0)
                {
                    hand_over();
                }
                else if(progress::ending_seen() || ! progress::ending_due())
                {
                    face_guide(n, direction_towards(n.x, n.y, cell_x, cell_y));
                    say_own_line(n.character);      // (Adam and Charly, to each other)

                    if(progress::ending_seen())
                    {
                        postgame_talk(g);
                    }
                    else
                    {
                        give_hint(g);
                    }
                }

                if(progress::ending_due())
                {
                    next = start_ending(guide_label(g), guide_label(1 - g));
                }

                g_hint_key = progress_key();
                update_news();

                for(npc* guide : guides)
                {
                    if(guide)
                    {
                        face_guide(*guide, DIR_DOWN);
                    }
                }

                face_player(old_dir);
                scripted = false;
            };

            // --- map extras: benches, reindeer, snowmen, hidden presents and snowballs

            auto name_label = [](int character) {
                bn::string<16> name(character_name(character));
                name.append(":");
                return name;
            };

            // Press A facing a bench: sit down on it (facing you), the music gets softer and the snow heavier,
            // and a box says something. Any button stands you up again, back where you were.
            auto sit_on_bench = [&](int bench_x, int bench_y) {
                constexpr int SIT_DY = -3;      // the sit frame's seat on the bench's planks
                int old_dir = dir;
                clear_info();
                sfx(bn::sound_items::sfx_select);
                bn::fixed sit_x = world_x(bench_x);
                bn::fixed sit_y = world_y(bench_y) + SIT_DY;
                player.set_tiles(player_item.tiles_item(), FRAME_SIT);
                player.set_horizontal_flip(false);
                player.set_position(sit_x, sit_y);
                sort_sprite(player, is_behind_something(sit_x, sit_y));
                player.set_z_order(-1);

                bool softened = bn::music::playing();
                bn::fixed old_volume = softened ? bn::music::volume() : bn::fixed(0);

                if(softened)
                {
                    bn::music::set_volume(old_volume * 2 / 5);
                }

                heavy_snow.emplace(6, 1);
                idle(40);

                // A plain box (no one speaks; decision 0057).
                SB_EV("bench sit at ", bench_x, ",", bench_y);
                say_line(NOBODY, *next_line(bench_lines, NOBODY, g_last.bench), NOBODY);
                idle(1);        // (the A that closed the box doesn't stand you up)

                while(! bn::keypad::a_pressed() && ! bn::keypad::b_pressed() && ! bn::keypad::start_pressed() &&
                      ! bn::keypad::up_pressed() && ! bn::keypad::down_pressed() && ! bn::keypad::left_pressed() &&
                      ! bn::keypad::right_pressed())
                {
                    idle(1);
                }

                if(softened && bn::music::playing())
                {
                    bn::music::set_volume(old_volume);
                }

                heavy_snow.reset();
                player.set_position(pos_x, pos_y);
                sort_sprite(player, is_behind_something(pos_x, pos_y));
                face_player(old_dir);
                sfx(bn::sound_items::sfx_land);
                update();       // (so the button that stood you up doesn't also walk or throw)
            };

            // Press A facing the reindeer yard: the nearest reindeer looks up, hops, and its nose glows red.
            auto pet_reindeer = [&](int which) {
                clear_info();
                bn::sprite_ptr& deer = which == 1 ? reindeer_b : reindeer_a;
                bn::fixed base_y = deer.y();
                deer_petted = which;
                deer_glow = 400;

                if(! deer_nose)
                {
                    deer_nose = bn::sprite_items::world_fx.create_sprite(0, 0, 10);
                    deer_nose->set_camera(camera);
                    deer_nose->set_bg_priority(1);
                    deer_nose->set_z_order(-1);
                }

                sfx(bn::sound_items::sfx_jump);

                for(int hop = 0; hop < 2; ++hop)
                {
                    for(int i = 1; i <= 14; ++i)
                    {
                        bn::fixed k = bn::fixed(i) / 14;
                        deer.set_y(base_y - bn::fixed(6) * k * (1 - k) * 4);
                        idle(1);
                    }
                }

                deer.set_y(base_y);
                take_effect(1);
                sfx(bn::sound_items::sfx_confirm);

                for(int i = 0; i < 45; ++i)
                {
                    effect.set_position(deer.x() + 4, deer.y() - 22 - i / 3);
                    idle(1);
                }

                effect.set_visible(false);
                message("The reindeer nuzzles you.", "Its nose glows!");
                deer_glow = bn::min(deer_glow, 180);        // it keeps glowing a few more seconds
            };

            // Press A facing a snowman: the next outfit (bare, top hat, scarf, earmuffs, bare ...), saved.
            auto change_outfit = [&](int i) {
                int outfit = (progress::snowman_outfit(i) + 1) % progress::SNOWMAN_OUTFITS;
                progress::set_snowman_outfit(i, outfit);
                dress_snowman(i);
                sfx(outfit ? bn::sound_items::sfx_confirm : bn::sound_items::sfx_whoosh);

                if(! (g_outfits_told & (1 << outfit)))
                {
                    g_outfits_told |= 1 << outfit;
                    clear_info();
                    idle(10);
                    message(outfit_lines[outfit][0], outfit_lines[outfit][1]);
                }
            };

            // Dressing up Aiden's snowman (decision 0048): a menu with its hat, scarf and nose. A on a row puts on the next
            // one (you see it on the snowman at once), "Done" (or B) keeps it: saved. `speaker` is whoever stands by
            // it and talks you through it (nullptr: you pressed A on the snowman itself).
            auto design_snowman = [&](npc* speaker) {
                constexpr const char* hat_names[progress::AIDEN_SNOWMAN_HATS] = { "None", "Top hat", "Santa", "Beanie" };
                constexpr const char* scarf_names[progress::AIDEN_SNOWMAN_SCARVES] = { "None", "Red", "Green", "Blue" };
                constexpr const char* nose_names[progress::AIDEN_SNOWMAN_NOSES] = { "Carrot", "Coal", "Berry" };
                bool yours = player_character() == chr::AIDEN;
                clear_info();
                sfx(bn::sound_items::sfx_select);

                if(speaker)
                {
                    say_tip(chr::AIDEN, say_own_line(chr::AIDEN));
                }

                progress::snowman_design d = progress::aiden_snowman();
                int cursor = 0;

                while(true)
                {
                    bn::string<20> rows[3];
                    rows[0].append("Hat: ");
                    rows[0].append(hat_names[d.hat]);
                    rows[1].append("Scarf: ");
                    rows[1].append(scarf_names[d.scarf]);
                    rows[2].append("Nose: ");
                    rows[2].append(nose_names[d.nose]);
                    bn::string_view items[4] = { rows[0], rows[1], rows[2], "Done" };
                    int choice = menu(15, 1, items, cursor, true);

                    if(choice < 0 || choice == 3)
                    {
                        break;
                    }

                    if(choice == 0)
                    {
                        d.hat = (d.hat + 1) % progress::AIDEN_SNOWMAN_HATS;
                    }
                    else if(choice == 1)
                    {
                        d.scarf = (d.scarf + 1) % progress::AIDEN_SNOWMAN_SCARVES;
                    }
                    else
                    {
                        d.nose = (d.nose + 1) % progress::AIDEN_SNOWMAN_NOSES;
                    }

                    dress_aiden_snowman(d);
                    sfx(bn::sound_items::sfx_select);
                    cursor = choice;
                }

                progress::set_aiden_snowman(d);
                sfx(bn::sound_items::sfx_confirm);
                SB_EV("living town: Aiden's snowman hat ", d.hat, " scarf ", d.scarf, " nose ", d.nose);

                if(speaker)
                {
                    int turn = g_aiden_turn++ % 3;
                    const char* const* line = aiden_snowman_lines[turn];      // (Easton too: 0073)
                    bool sister = player_character() == chr::ELLA || player_character() == chr::ALYSSA;
                    message("Aiden:", turn == 0 && sister ? "Our cat Easton watched! He" : line[0], line[1]);
                }
                else
                {
                    message(yours ? "Your snowman looks great!" : "Aiden's snowman looks great!");
                }
            };

            auto snowman_at = [](int x, int y) {
                for(int i = 0; i < world_snowman_count; ++i)
                {
                    if(world_snowmen[i].x == x && world_snowmen[i].y == y)
                    {
                        return i;
                    }
                }

                return -1;
            };

            auto bench_at = [](int x, int y) {
                for(const world_cell& bench : world_benches)
                {
                    if(bench.x == x && bench.y == y)
                    {
                        return true;
                    }
                }

                return false;
            };

            auto present_at = [&](int x, int y) {
                for(int i = 0; i < world_present_count; ++i)
                {
                    if(presents[i] && world_present_spots[i].x == x && world_present_spots[i].y == y)
                    {
                        return i;
                    }
                }

                return -1;
            };

            // Something in the air over the ground line `line` (a map sprite y), `half` px each way, against the top layer, as
            // world_depth's bits: 1 = something standing lower covers it, 0 = it's only over things further back, 2 = neither.
            auto top_layer_depth = [](const bn::sprite_ptr& sprite, int half, int line) {
                int x = sprite.x().integer() + HALF_MAP, y = sprite.y().integer() + HALF_MAP;
                bool over = false;

                for(const world_object& o : world_objects)
                {
                    if(x + half > o.x0 && x - half < o.x1 && y + half > o.top && y - half < o.base)
                    {
                        if(o.base > line + HALF_MAP)
                        {
                            return 1;
                        }

                        over = true;
                    }
                }

                return over ? 0 : 2;
            };

            // A twinkle that flashes around a point for `frames` frames.
            auto twinkle_at = [&](bn::fixed x, bn::fixed y, int frames) {
                bn::sprite_ptr twinkle = bn::sprite_items::world_ornaments.create_sprite(0, 0, 23);
                twinkle.set_camera(camera);
                twinkle.set_bg_priority(1);
                twinkle.set_z_order(-1);
                constexpr int twinkle_x[4] = { 7, -7, 6, -5 };
                constexpr int twinkle_y[4] = { -6, -2, 5, -8 };

                for(int i = 0; i < frames; ++i)
                {
                    int t = (i / 16) % 4;
                    twinkle.set_visible(i % 16 < 9);
                    twinkle.set_position(x + twinkle_x[t], y + twinkle_y[t]);
                    idle(1);
                }
            };

            // Every present found: the guides say thanks. An ornament still to hand over comes first, then the ending if
            // every Gold is on the tree (decision 0105), or how many Golds are left.
            auto all_presents_found = [&]() {
                int old_dir = dir;
                scripted = true;
                animate_extras();
                bn::string<48> all("ALL ");
                all.append(count_in_capitals(progress::PRESENT_COUNT));
                all.append("?! Thanks for finding");
                message(guide_label(0), all, "our lost presents!");

                if(progress::pending_handover_game() >= 0)
                {
                    hand_over();
                }

                if(progress::ending_due())
                {
                    next = start_ending(guide_label(0), guide_label(1));
                }
                else if(progress::ending_seen())
                {
                    message(guide_label(1), "Now everyone has a present", "under the tree. Yay!");
                }
                else
                {
                    int left = GAME_COUNT - progress::gold_count();
                    bn::string<48> golds("Now ");
                    golds.append(to_text(left));
                    golds.append(left == 1 ? " more Gold, and" : " more Golds, and");
                    message(guide_label(1), golds, "the golden star goes up!");
                }

                update();       // (so the A that closed the box doesn't also throw a snowball)
                update_news();
                face_player(old_dir);
                scripted = false;
            };

            // Walk onto a hidden present (or face it and press A): it rises over your head with a jingle, then flies to
            // its slot under the big tree. The presents are all far from the tree, so the camera follows it there (like
            // an ornament's flight in hand_over()), shows it landing and pans back (about 2 s; A or B skips to the end).
            auto collect_present = [&](int i) {
                clear_info();
                presents[i].reset();
                progress::set_present_found(i);
                bn::sprite_ptr prize = bn::sprite_items::world_fx.create_sprite(pos_x, pos_y - 24, PRESENT_GLINT_FRAME + i);
                prize.set_camera(camera);
                prize.set_bg_priority(1);
                prize.set_z_order(-1);
                player.set_tiles(player_item.tiles_item(), FRAME_CHEER);
                player.set_horizontal_flip(false);
                play_jingle(bn::music_items::jingle_record);

                // From the top of your head (a Santa hat too), never over your face (decision 0109), and behind anything that
                // stands in front of you and reaches up there.
                for(int rise = 0; rise <= 24; ++rise)
                {
                    prize.set_position(pos_x, bn::max(pos_y - 24 - rise / 3, bn::fixed(9 - HALF_MAP)));   // (on the map)
                    prize.set_bg_priority(top_layer_depth(prize, 7, pos_y.integer() + FEET_OFFSET) == 1 ? PRIORITY_BEHIND : 1);
                    idle(1);
                }

                sfx(bn::sound_items::sfx_record);
                twinkle_at(prize.x(), prize.y(), 48);
                prize.set_bg_priority(1);       // (it flies off over everything)
                // Who it's for (present_owner: present i is for character i), and how many are found.
                int owner = present_owner(i);
                bn::string<32> whose("A present for ");
                whose.append(owner == player_character() ? "you" : character_name(owner));
                whose.append("!");
                bn::string<32> count(to_text(progress::presents_found_count()));
                count.append(" of ");
                count.append(to_text(progress::PRESENT_COUNT));
                count.append(" found.");
                message(whose, count, "It goes under the tree!");

                // ... and off it goes to the tree.
                int from_x = prize.x().right_shift_integer();
                int from_y = prize.y().right_shift_integer();
                int slot_x = world_tree_present_slots[i].x - HALF_MAP;
                int slot_y = world_tree_present_slots[i].y - HALF_MAP;
                int home_x = cam_x.right_shift_integer();
                int home_y = cam_y.right_shift_integer();
                int look_y = slot_y - 24;       // (the camera aims a little above the slot: the tree and the pile)
                bool pan = bn::abs(slot_x - home_x) > 104 || bn::abs(slot_y - home_y) > 64;
                int flight = pan ? bn::min(56, 32 + (bn::abs(slot_x - from_x) + bn::abs(slot_y - from_y)) / 10) : 32;
                bool skip = false;
                bool armed = false;     // (the A that closed the speech box doesn't count)
                auto ease = [](int t) { return t * t / 1000 * (3000 - 2 * t) / 1000; };     // slow at both ends
                auto skip_pressed = [&]() {
                    skip = skip || (pan && armed && (bn::keypad::a_pressed() || bn::keypad::b_pressed()));
                    return skip;
                };

                prize.set_tiles(bn::sprite_items::world_fx.tiles_item(), PRESENT_FRAME + i);
                sfx(bn::sound_items::sfx_whoosh);
                bool landing = false;

                for(int f = 1; f <= flight && ! skip_pressed(); ++f)
                {
                    int t = f * 1000 / flight;
                    int e = pan ? ease(t) : t;
                    int px = from_x + (slot_x - from_x) * e / 1000;
                    int py = from_y + (slot_y - from_y) * e / 1000 - 96 * t / 1000 * (1000 - t) / 1000;
                    prize.set_position(px, py);

                    // Near the tree it drops in under the branches, smaller, like the rest of the pile (living town,
                    // decision 0039): between the two map layers, behind the branches and behind the guides, never
                    // over them. (Higher up, on its way, it flies over everything.)
                    if(! landing && bn::abs(px - slot_x) + bn::abs(py - slot_y) < 48)
                    {
                        landing = true;
                        prize.set_tiles(bn::sprite_items::world_fx.tiles_item(), PILE_FRAME + i);
                        prize.set_bg_priority(GROUND_PRIORITY);
                        prize.set_z_order(2);
                    }

                    if(pan)
                    {
                        pan_camera(home_x + (slot_x - home_x) * e / 1000, home_y + (look_y - home_y) * e / 1000);
                    }

                    idle(1);
                    armed = true;
                }

                prize.set_visible(false);       // (the one under the tree takes over)
                place_tree_present(i);
                sfx(bn::sound_items::sfx_confirm);
                SB_EV("present under the tree ", i);
#ifdef SB_DEV
                if(pan && ! skip)
                {
                    bn::string<32> shot("present_tree_");
                    shot.append(to_text(i));
                    SB_SHOT(shot);
                }
#endif

                if(pan)
                {
                    for(int f = 0; f < 32 && ! skip_pressed(); ++f)
                    {
                        idle(1);
                    }

                    int from_cam_x = cam_x.right_shift_integer();
                    int from_cam_y = cam_y.right_shift_integer();

                    for(int f = 1; f <= 32 && ! skip_pressed(); ++f)
                    {
                        int e = ease(f * 1000 / 32);
                        pan_camera(from_cam_x + (home_x - from_cam_x) * e / 1000,
                                   from_cam_y + (home_y - from_cam_y) * e / 1000);
                        idle(1);
                    }

                    pan_camera(home_x, home_y);
                }

                play_music(bn::music_items::map_song);
                face_player(dir);

                if(progress::presents_left() == 0)
                {
                    all_presents_found();
                }
            };

            // --- the igloo's fisher (npc_role::IGLOO_FISHER, decisions 0022 and 0037): Billy, or Lillian when you
            // play as Billy. Her lines talk to Billy (you, the player, right here): never as if Billy were
            // away. Adam's rule (decision 0037): nobody on the map ever explains HOW to catch the King. Ice Fishing's
            // swim-by hints teach that; the fisher only tells the legend, gives the golden bait and cheers you on.
            //   - Before the fishing Gold: the King of the Pond is a mystery (and the old ice tip).
            //   - Right after the Gold's handover: the fisher walks up to you with the legend and the bait
            //     (fisher_walks_up_with_bait(); talking to them gives it too if that couldn't happen).
            //   - With the bait: short lines about the King and the bait, rotating, until he's caught.
            //   - Back on the map after a catch: the fisher walks up, thanks you and hangs the trophy over the igloo
            //     door (fisher_thanks_for_king()). Then the brag lines, and the trophy has a plaque (A facing it).
            auto igloo_fisher = [&]() -> npc* {
                for(npc& n : npcs)
                {
                    if(n.spot < world_npc_spot_count && spot_role(n.spot) == npc_role::IGLOO_FISHER)
                    {
                        return &n;
                    }
                }

                return nullptr;
            };

            auto fisher_line = [&](const npc& n, const bn::string_view& line1, const bn::string_view& line2) {
                message(name_label(n.character), line1, line2);
            };

            // "<before><your name><after>" (the stand-in talking to Billy: "Gold at Ice Fishing, Billy!").
            auto with_you = [&](const char* before, const char* after) {
                bn::string<48> text(before);
                text.append(character_name(player_character()));
                text.append(after);
                return text;
            };

            // The fisher (or anyone else who walks up to you: Bo, Cheng, Cherry) and you turn to each other. The igloo's rod
            // goes away when it's the fisher (it only fits facing the hole).
            auto fisher_faces_you = [&](npc& n) {
                face_guide(n, direction_towards(n.x, n.y, cell_x, cell_y));
                face_player(direction_towards(cell_x, cell_y, n.x, n.y));

                if(igloo_rod && &n == igloo_fisher())
                {
                    igloo_rod->set_visible(false);
                }
            };

            // Back at the igloo: facing the hole, rod in hand.
            auto fisher_fishes = [&](npc& n) {
                face_guide(n, DIR_DOWN);

                if(igloo_rod)
                {
                    igloo_rod->set_visible(n.x == world_igloo_fisher_spot.x && n.y == world_igloo_fisher_spot.y);
                }
            };

            // Where the fisher may walk: like the guides (not the ice, not you), and nobody else's cell either.
            auto fisher_can_walk = [&](int x, int y) {
                return guide_can_walk(x, y) && ! npc_at(x, y);
            };

            // "Hey, Ella! Wait up!": the fisher calls you, with a "!" over their head, and you turn to each other.
            auto fisher_calls_you = [&](npc& n, const bn::string_view& call) {
                fisher_faces_you(n);
                bn::sprite_ptr bubble = bn::sprite_items::world_fx.create_sprite(n.sprite.x() + 3, n.sprite.y() - 25, 2);
                bubble.set_camera(camera);
                bubble.set_bg_priority(1);
                bubble.set_z_order(-1);
                sfx(bn::sound_items::sfx_select);
                idle(30);
                fisher_line(n, call, "");
            };

            // The fisher walks up to you: to the free cell beside you nearest to them, preferring your left or right
            // (side by side, both in plain sight: a few steps more are fine), else above or below you. Steps that
            // would be off the screen are skipped, so from far away they just walk into view. They call you first
            // (`call`, with the "!"), but only once they're on the screen (living town, decision 0039: the "!" over
            // someone you can't see meant nothing), and not at all when there's no way to you: then this returns
            // false and nobody moves or calls. Once beside you, you face each other, whichever side it is (decision
            // 0071: the last step of the way can be sideways, under you).
            auto fisher_walks_to_you = [&](npc& n, const bn::string_view& call) {
                if(bn::abs(n.x - cell_x) + bn::abs(n.y - cell_y) == 1)
                {
                    fisher_calls_you(n, call);
                    return true;        // (right beside you already)
                }

                cell_path best;
                bool found = false;
                int best_cost = 0;
                constexpr int dirs[4] = { DIR_LEFT, DIR_RIGHT, DIR_UP, DIR_DOWN };
                constexpr int ABOVE_OR_BELOW = 4;       // (extra steps a cell beside you is worth)

                for(int d : dirs)
                {
                    int x = cell_x + (d == DIR_LEFT ? -1 : d == DIR_RIGHT ? 1 : 0);
                    int y = cell_y + (d == DIR_UP ? -1 : d == DIR_DOWN ? 1 : 0);
                    cell_path path;

                    if(fisher_can_walk(x, y) && find_path(n.x, n.y, x, y, fisher_can_walk, path))
                    {
                        int cost = path.length + (d == DIR_UP || d == DIR_DOWN ? ABOVE_OR_BELOW : 0);

                        if(! found || cost < best_cost)
                        {
                            best = path;
                            best_cost = cost;
                            found = true;
                        }
                    }
                }

                if(! found)
                {
                    SB_EV("igloo fisher can't reach you at ", cell_x, ",", cell_y);
                    return false;
                }

                // Skip the steps off the screen (the camera stays on you): someone who starts out of sight is put on
                // the last cell of the way that is still out of sight, walks into view (decision 0088: they used to
                // just appear), and calls you from the first cell well inside the screen, so the "!" is seen.
                // (Someone already half in view isn't moved: they'd visibly jump.)
                auto on_screen = [&](int x, int y, int margin) {
                    return bn::abs(world_x(x) - cam_x) <= 120 - margin && bn::abs(world_y(y) - cam_y) <= 80 - margin;
                };
                int first = 0;

                if(! on_screen(n.x, n.y, 0))
                {
                    while(first < best.length - 1 && ! on_screen(best.x[first], best.y[first], CELL))
                    {
                        ++first;
                    }

                    int from = first - 1;       // (-1: where they stand now)

                    while(from >= 0 && on_screen(best.x[from], best.y[from], -CELL - 8))
                    {
                        --from;
                    }

                    if(from >= 0)
                    {
                        put_guide(n, best.x[from], best.y[from]);
                    }

                    ++first;    // (after the call: on from the next cell)
                    npc* in[2] = { &n, nullptr };
                    cell_path way_in[2];
                    way_in[0].length = first - (from + 1);

                    for(int i = 0; i < way_in[0].length; ++i)
                    {
                        way_in[0].x[i] = best.x[from + 1 + i];
                        way_in[0].y[i] = best.y[from + 1 + i];
                    }

                    SB_EV("walk-up from off the screen: ", way_in[0].length, " cells into view");
                    walk_npcs(in, way_in, false);
                }

                fisher_calls_you(n, call);
                npc* who[2] = { &n, nullptr };
                cell_path paths[2];
                paths[0].length = best.length - first;

                for(int i = 0; i < paths[0].length; ++i)
                {
                    paths[0].x[i] = best.x[first + i];
                    paths[0].y[i] = best.y[first + i];
                }

                walk_npcs(who, paths, false);
                fisher_faces_you(n);
                SB_EV("igloo fisher walked up to you at ", cell_x, ",", cell_y);
                return true;
            };

            // ... and back to the igloo (off the screen they're simply back), facing the hole.
            auto fisher_goes_home = [&](npc& n) {
                int hx = world_igloo_fisher_spot.x, hy = world_igloo_fisher_spot.y;
                npc* who[2] = { &n, nullptr };
                cell_path paths[2];

                if(! (n.x == hx && n.y == hy) && find_path(n.x, n.y, hx, hy, fisher_can_walk, paths[0]))
                {
                    walk_npcs(who, paths, true);
                }

                put_guide(n, hx, hy);
                fisher_fishes(n);
            };

            // The legend and the golden King bait (once): it rises over your head with a jingle. No rules about how
            // to catch him (decision 0037).
            auto fisher_gives_bait = [&](npc& n) {
                bool stood_in = npc_role_stood_in(npc_role::IGLOO_FISHER, player_character());
                fisher_faces_you(n);

                if(stood_in)
                {
                    fisher_line(n, with_you("Gold at Ice Fishing, ", "!"), "Then it's time!");
                    fisher_line(n, "Remember the KING OF THE", "POND, under this very ice?");
                    fisher_line(n, "You always said he's the", "biggest fish in the world...");
                    fisher_line(n, "...and he's never once", "taken your hook!");
                    fisher_line(n, "You left your secret golden", "bait in the igloo. Here!");
                }
                else
                {
                    fisher_line(n, "Gold at Ice Fishing? Wow!", "Then you're ready. Listen...");
                    fisher_line(n, "Something lives under this", "ice: the KING OF THE POND.");
                    fisher_line(n, "The biggest fish in the", "world! Nobody's caught him.");
                    fisher_line(n, "I've fished here all my life.", "He's never once bitten!");
                    fisher_line(n, "So I want you to have this:", "my secret golden bait!");
                }

                progress::give_king_bait();
                clear_info();
                bn::sprite_ptr prize = bn::sprite_items::world_fx.create_sprite(pos_x, pos_y - 8, KING_BAIT_FRAME);
                prize.set_camera(camera);
                prize.set_bg_priority(1);
                prize.set_z_order(-1);
                player.set_tiles(player_item.tiles_item(), FRAME_CHEER);
                player.set_horizontal_flip(false);
                play_jingle(bn::music_items::jingle_record);

                for(int rise = 0; rise <= 24; ++rise)
                {
                    prize.set_position(pos_x, pos_y - 8 - rise);
                    idle(1);
                }

                sfx(bn::sound_items::sfx_record);
                SB_SHOT("igloo_king_bait");
                twinkle_at(prize.x(), prize.y(), 48);
                message("You got the golden King bait!", "Take it to Ice Fishing!");
                prize.set_visible(false);
                play_music(bn::music_items::map_song);
                fisher_faces_you(n);

                if(stood_in)
                {
                    fisher_line(n, with_you("This could be the day, ", "!"), "I'll be cheering for you!");
                }
                else
                {
                    fisher_line(n, "Maybe YOU can catch him.", "Good luck out there!");
                }

                g_igloo_turn = 0;       // (next time: the first of the short lines)
            };

            // Right after the fishing Gold's handover (or on the next visit to the map, if the ending came first):
            // the fisher calls you and walks up with the bait, then goes back to fishing. Adam: "very important" that
            // it's clear. Returns false if they couldn't reach you (then talking to them gives the bait).
            auto fisher_walks_up_with_bait = [&](npc& n) {
                scripted = true;
                AUDIT_SCENE("king_bait")
                SB_EV("igloo fisher walks up with the bait: ", character_name(n.character));
                bool reached = fisher_walks_to_you(n, with_you(npc_role_stood_in(npc_role::IGLOO_FISHER,
                                                                                 player_character()) ? "" : "Hey, ",
                                                               "! Wait up!"));

                if(reached)
                {
                    idle(6);
                    SB_SHOT("igloo_walkup_bait");
                    fisher_gives_bait(n);
                }

                fisher_goes_home(n);
                scripted = false;
                return reached;
            };

            // The fisher hangs the King's trophy over the igloo's door: it drops into place with a twinkle and the
            // record jingle. When the igloo is off the screen the camera goes to look, then comes back.
            auto fisher_hangs_trophy = [&](npc& n) {
                int home_x = cam_x.right_shift_integer();
                int home_y = cam_y.right_shift_integer();
                int tx = world_igloo_trophy.x - HALF_MAP;
                int ty = world_igloo_trophy.y - HALF_MAP;
                bool pan = bn::abs(tx - home_x) > 96 || bn::abs(ty - home_y) > 48;
                auto ease = [](int t) { return t * t / 1000 * (3000 - 2 * t) / 1000; };     // slow at both ends
                auto pan_between = [&](int x0, int y0, int x1, int y1) {
                    for(int i = 1; i <= 32; ++i)
                    {
                        int e = ease(i * 1000 / 32);
                        pan_camera(x0 + (x1 - x0) * e / 1000, y0 + (y1 - y0) * e / 1000);
                        idle(1);
                    }
                };

                if(pan)
                {
                    pan_between(home_x, home_y, tx, ty + 24);
                    idle(8);
                }

                face_guide(n, DIR_LEFT);        // (the igloo is on their left)

                if(igloo_rod)
                {
                    igloo_rod->set_visible(false);
                }

                idle(12);
                progress::hang_king_trophy(player_character());
                make_igloo_trophy();
                sfx(bn::sound_items::sfx_whoosh);

                for(int i = 0; i <= 10; ++i)
                {
                    igloo_trophy->set_y(ty - 10 + i);
                    idle(1);
                }

                sfx(bn::sound_items::sfx_confirm);
                play_jingle(bn::music_items::jingle_record);
                twinkle_at(tx, ty, 48);
                SB_SHOT("igloo_trophy_hung");
                bool stood_in = npc_role_stood_in(npc_role::IGLOO_FISHER, player_character());

                if(stood_in)
                {
                    fisher_line(n, "There! Your King, Billy,", "right over your door!");
                    fisher_line(n, "The whole park will know", "who caught him!");
                }
                else
                {
                    fisher_line(n, "There! The King of the Pond,", "right over my door!");
                    fisher_line(n, with_you("Thank you, ", "! Best day"), "of my whole life!");
                }

                play_music(bn::music_items::map_song);

                if(pan)
                {
                    pan_between(cam_x.right_shift_integer(), cam_y.right_shift_integer(), home_x, home_y);
                    pan_camera(home_x, home_y);
                }

                fisher_fishes(n);
                g_igloo_turn = 0;
            };

            // Back on the map after catching the King (trophy not up yet): the fisher runs up, thanks you, goes back
            // and hangs the trophy over the igloo's door.
            auto fisher_thanks_for_king = [&](npc& n) {
                scripted = true;
                bool stood_in = npc_role_stood_in(npc_role::IGLOO_FISHER, player_character());
                AUDIT_SCENE("king_caught")
                SB_EV("igloo fisher thanks you for the King: ", character_name(n.character));
                if(fisher_walks_to_you(n, with_you("", "!! You did it!!")))
                {
                    idle(6);
                    SB_SHOT("igloo_walkup_king");

                    if(stood_in)
                    {
                        fisher_line(n, "Oh my goodness, Billy! You", "caught the KING OF THE POND!");
                        fisher_line(n, "After all those years of", "trying! I'm so happy!");
                        fisher_line(n, "I carved a King plaque for", "your igloo. Come and see!");
                    }
                    else
                    {
                        fisher_line(n, "Oh my goodness, THANK YOU!", "You caught the KING!");
                        fisher_line(n, "All my life I dreamed of", "seeing him. And you did it!");
                        fisher_line(n, "I carved a King plaque for", "this day. Come and see!");
                    }
                }

                fisher_goes_home(n);
                fisher_hangs_trophy(n);
                scripted = false;
            };

            // When the map opens (after the intro and any handovers): the King's trophy to hang, or the bait to give.
            auto igloo_news_on_arrival = [&]() {
                npc* n = igloo_fisher();

                if(! n || ! progress::intro_seen())
                {
                    return;
                }

                if(progress::king_caught_count() > 0 && ! progress::king_trophy_hung())
                {
                    fisher_thanks_for_king(*n);
                    update_news();
                }
                else if(progress::earned_tier(GAME_FISHING) >= progress::TIER_GOLD && ! progress::has_king_bait())
                {
                    fisher_walks_up_with_bait(*n);
                    update_news();
                }
            };

            // You hand Bo the golden paddle (decision 0108): it goes from you into his raised hand and he cheers. `bo` is
            // nullptr when you're Bo (or he couldn't reach you): you hold it up yourself. Returns the paddle: it stays up
            // while it exists.
            auto give_golden_paddle = [&](npc* bo) {
                clear_info();
                bn::sprite_ptr prize = bn::sprite_items::world_fx.create_sprite(pos_x, pos_y, GOLDEN_PADDLE_FRAME);
                prize.set_camera(camera);
                prize.set_bg_priority(1);
                prize.set_z_order(-1);
                bn::sprite_ptr& keeper = bo ? bo->sprite : player;
                bn::fixed to_x = keeper.x() + 7, to_y = keeper.y() - 9;     // (the raised hand)
                constexpr int FLIGHT = 32;

                for(int t = 1; t <= FLIGHT; ++t)
                {
                    int arc = 12 * 4 * t * (FLIGHT - t) / (FLIGHT * FLIGHT);
                    prize.set_position(pos_x + (to_x - pos_x) * t / FLIGHT, pos_y + (to_y - pos_y) * t / FLIGHT - arc);
                    idle(1);
                }

                keeper.set_tiles((bo ? character_sprite(bo->character) : player_item).tiles_item(), FRAME_CHEER);
                keeper.set_horizontal_flip(false);
                sfx(bn::sound_items::sfx_record);
                SB_SHOT("golden_paddle_to_bo");
                twinkle_at(prize.x(), prize.y(), 48);
                player_character() == chr::BO ?
                    message("You hold up the golden paddle!", "You'll look after it and", "lend it to everyone.") :
                    message("You gave Bo the golden paddle!");
                return prize;
            };

            // Bo walks up to you, says his lines and goes back to his ball. When you're Bo, Cheng runs over instead, then
            // runs on (decision 0075). After line `give_after` (0: never) the golden paddle goes to Bo (decision 0108).
            auto pong_walkup = [&]([[maybe_unused]] const char* shot, const char* const (*lines)[2], int count,
                                   int give_after = 0) {
                bool me = player_character() == chr::BO;
                npc* n = me ? jogger : bouncer;
                scripted = true;
                AUDIT_SCENE("malong")
                SB_EV("malong walk-up: ", n ? character_name(n->character) : "nobody");

                if(n)
                {
                    settle(*n);
                }

                world_cell home = n ? world_cell{ n->x, n->y } : world_cell{ 0, 0 };
                bool reached = n && fisher_walks_to_you(*n, with_you(me ? "Bo! " : "Hey, ", "!"));

                if(reached)
                {
                    idle(6);
                    SB_SHOT(shot);
                }

                bn::string<16> label;

                if(n)
                {
                    label = name_label(n->character);
                }

                sfx(bn::sound_items::sfx_confirm);
                bn::optional<bn::sprite_ptr> prize;

                for(int i = 0; i < count; ++i)
                {
                    message(label, lines[i][0], lines[i][1]);

                    if(i + 1 == give_after)
                    {
                        prize = give_golden_paddle(me || ! reached ? nullptr : n);
                    }
                }

                if(prize)
                {
                    prize.reset();
                    face_player(n ? direction_towards(cell_x, cell_y, n->x, n->y) : DIR_DOWN);
                }

                if(n)
                {
                    npc* who[2] = { n, nullptr };
                    cell_path paths[2];

                    if(! (n->x == home.x && n->y == home.y) &&
                       find_path(n->x, n->y, home.x, home.y, fisher_can_walk, paths[0]))
                    {
                        walk_npcs(who, paths, true);
                    }

                    put_guide(*n, home.x, home.y);
                    n->sprite.set_tiles(character_sprite(n->character).tiles_item(), FRAME_DOWN);
                    n->sprite.set_horizontal_flip(false);

                    if(n == jogger)
                    {
                        put_jogger(g_jog_index);        // (and on with his lap)
                    }
                }

                update_news();
                scripted = false;
            };

            // Ma Long's news (decision 0048): once Ping Pong's Gold is earned (right after its handover), Bo walks up to you,
            // once: you're so good, who Ma Long is, he wants to play you, and how (decision 0071).
            auto malong_news_on_arrival = [&]() {
                if(! progress::intro_seen() || ! progress::malong_unlocked() || progress::malong_announced())
                {
                    return;
                }

                if(progress::malong_beaten())
                {
                    progress::set_malong_announced();   // (beaten before the walk-up existed: no news to bring)
                    return;
                }

                // TEXT IN SYNC: the last line, with the Level row of Ping Pong's menu (choose_settings() in pingpong.cpp)
                constexpr const char* from_bo[6][2] = {
                    { "WOW! You're SO good at ping", "pong! You even won on Hard!" },
                    { "Have you heard of Ma Long?", "He's a legend from China!" },
                    { "He's won SIX Olympic golds!", "Many call him the best ever." },
                    { "And guess what? He saw how", "good you are..." },
                    { "...and now he wants to play", "YOU! Can you believe it?!" },
                    { "Go back to the Rec Hall and", "set the Level to Ma Long!" },
                };
                constexpr const char* from_cheng[6][2] = {
                    { "Huff... puff... I ran all the", "way! You won on Hard, Bo!" },
                    { "And somebody saw you play.", "Ready? MA LONG!" },
                    { "Yes, THAT Ma Long! The legend", "with SIX Olympic golds!" },
                    { "He says you're really, really", "good..." },
                    { "...and he wants to play YOU!", "I had to run and tell you!" },
                    { "Go back to the Rec Hall and", "set the Level to Ma Long!" },
                };
                pong_walkup("malong_walkup", player_character() == chr::BO ? from_cheng : from_bo, 6);
                progress::set_malong_announced();
            };

            // The first time you come out after beating Ma Long, Bo walks up to cheer, once (decision 0098; a save that had
            // beaten him before gets it the next time it's on the map), and you give him the golden paddle (decision
            // 0108). malong_cheered() = he has it: a save that saw the old cheer counts as having given it.
            auto malong_cheer_on_arrival = [&]() {
                if(! progress::intro_seen() || ! progress::malong_beaten() || progress::malong_cheered())
                {
                    return;
                }

                constexpr const char* from_bo[5][2] = {
                    { "You beat MA LONG?! WOW!", "I watched the whole match!" },
                    { "He has SIX Olympic golds, and", "YOU won! You're a legend too!" },
                    { "And that golden paddle is SO", "cool! Can I hold it? Please?" },
                    { "WOW, it's so shiny! I can", "really keep it?! THANK YOU!!" },
                    { "I'll take good care of it, and", "lend it to anyone who plays!" },
                };
                constexpr const char* from_cheng[5][2] = {
                    { "Huff... puff... Is it true?!", "You beat MA LONG?!" },
                    { "He has SIX Olympic golds, and", "YOU won! You're a legend too!" },
                    { "And the golden paddle! You", "should look after it, Bo..." },
                    { "...and lend it to everyone", "who plays ping pong!" },
                    { "And now, this calls for a", "victory lap!" },
                };
                bool me = player_character() == chr::BO;
                pong_walkup("malong_cheer", me ? from_cheng : from_bo, 5, me ? 4 : 3);
                progress::set_malong_cheered();
            };

            // The skis (decision 0065): once Snow Dash's Gold has been handed over (right after the handover; a save
            // that already had it gets the visit the next time it's on the map), Cherry walks up to you, once: sledding
            // is too easy for you, she'll teach you to ski, and she gives you a pair of skis, which open Snow Dash's
            // Endless. Playing as Cherry nobody walks up: she gets her own skis out. Then she goes back to her knitting.
            auto skis_news_on_arrival = [&]() {
                if(! progress::intro_seen() || progress::awarded_tier(GAME_SLED) < progress::TIER_GOLD ||
                   progress::skis_visit_done())
                {
                    return;
                }

                scripted = true;
                bool me = player_character() == chr::CHERRY;
                npc* n = nullptr;

                if(! me)
                {
                    n = knitter;

                    for(npc& other : npcs)
                    {
                        if(! n && other.character == chr::CHERRY)
                        {
                            n = &other;
                        }
                    }
                }

                AUDIT_SCENE("skis")
                SB_EV("skis walk-up: ", me ? "Cherry gets her own out" : n ? "Cherry" : "nobody");
                bn::string<16> label = name_label(chr::CHERRY);
                knit_hold = true;
                bool reached = n && fisher_walks_to_you(*n, with_you("", "! Wait up!"));

                if(reached)
                {
                    idle(6);
                    SB_SHOT("skis_walkup");
                }

                if(me)
                {
                    message(label, "A Gold on my sled! Now it's", "time to get my skis out!");
                }
                else
                {
                    message(label, "Gold at Snow Dash? Wow!", "Sledding's too easy for you.");
                    message(label, "Time you learned to ski! I'll", "teach you. These are for you!");
                }

                progress::unlock_skis();
                progress::set_skis_visit_done();
                clear_info();
                bn::sprite_ptr prize = bn::sprite_items::world_fx.create_sprite(pos_x, pos_y - 8, SKIS_FRAME);
                prize.set_camera(camera);
                prize.set_bg_priority(1);
                prize.set_z_order(-1);
                player.set_tiles(player_item.tiles_item(), FRAME_CHEER);
                player.set_horizontal_flip(false);
                play_jingle(bn::music_items::jingle_record);

                for(int rise = 0; rise <= 24; ++rise)
                {
                    prize.set_position(pos_x, pos_y - 8 - rise);
                    idle(1);
                }

                sfx(bn::sound_items::sfx_record);
                SB_SHOT("skis_given");
                twinkle_at(prize.x(), prize.y(), 48);
                message(me ? "Your skis are out!" : "You got a pair of skis!", "Snow Dash Endless is open:",
                        "ski as far as you can!");
                prize.set_visible(false);
                play_music(bn::music_items::map_song);

                if(n)
                {
                    face_player(direction_towards(cell_x, cell_y, n->x, n->y));
                    message(label, "I'll ski with you at the", "start. See you up there!");
                    const world_npc_spot& home = world_npc_spots[n->spot];
                    npc* who[2] = { n, nullptr };
                    cell_path paths[2];

                    if(! (n->x == home.x && n->y == home.y) &&
                       find_path(n->x, n->y, home.x, home.y, fisher_can_walk, paths[0]))
                    {
                        walk_npcs(who, paths, true);
                    }

                    put_guide(*n, home.x, home.y);
                    n->sprite.set_tiles(character_sprite(n->character).tiles_item(), FRAME_DOWN);
                    n->sprite.set_horizontal_flip(false);
                }
                else
                {
                    face_player(DIR_DOWN);
                }

                knit_hold = false;
                knit_shown = -1;
                update_news();
                scripted = false;
            };

            // Alyssa hops off the resting pony (down) or back on, by the cell `at` beside it (decision 0113). She stays the
            // rider until she lands, so she's sorted with the pony (in front of it). Off the screen there's no hop.
            auto rider_hops = [&](npc& n, const world_cell& at, bool down) {
                const bn::sprite_tiles_item& tiles = character_sprite(n.character).tiles_item();
                rider = &n;
                rider_dx = 0;
                rider_dy = 0;
                n.sprite.set_tiles(tiles, FRAME_SIDE_SIT);

                if(bn::abs(pony_x - cam_x) < 136 && bn::abs(HORSE_Y - cam_y) < 112)
                {
                    constexpr int HOP = 20;
                    pony_tick(false);
                    bn::fixed to_x = world_x(at.x) - n.sprite.x(), to_y = world_y(at.y) - n.sprite.y();
                    sfx(bn::sound_items::sfx_jump, GLINT_VOLUME);

                    for(int i = 0; i <= HOP; ++i)
                    {
                        int t = down ? i : HOP - i;
                        rider_dx = to_x * t / HOP;
                        rider_dy = to_y * t / HOP - bn::fixed(10 * 4 * t * (HOP - t)) / (HOP * HOP);
                        idle(1);
                    }

                    rider_dx = 0;
                    rider_dy = 0;
                }

                if(down)
                {
                    rider = nullptr;
                    put_guide(n, at.x, at.y);
                    n.sprite.set_tiles(tiles, FRAME_DOWN);
                    n.sprite.set_horizontal_flip(false);
                }
                else
                {
                    pony_tick(false);
                    sort_people();
                }
            };

            // Where she gets off: at the pony's tail, else at its head (below it she'd be half behind the Stable's roof), if
            // there's a way to you from there. False: there's none.
            auto rider_way_down = [&](world_cell& at) {
                const world_cell cells[2] = { { rider->x + 1, rider->y }, { rider->x - 2, rider->y } };

                for(const world_cell& c : cells)
                {
                    if(! fisher_can_walk(c.x, c.y))
                    {
                        continue;
                    }

                    if(bn::abs(c.x - cell_x) + bn::abs(c.y - cell_y) == 1)
                    {
                        at = c;
                        return true;
                    }

                    for(int d = 0; d < 4; ++d)
                    {
                        int x = cell_x + (d == DIR_LEFT ? -1 : d == DIR_RIGHT ? 1 : 0);
                        int y = cell_y + (d == DIR_UP ? -1 : d == DIR_DOWN ? 1 : 0);
                        cell_path path;

                        if(fisher_can_walk(x, y) && find_path(c.x, c.y, x, y, fisher_can_walk, path))
                        {
                            at = c;
                            return true;
                        }
                    }
                }

                return false;
            };

            // The pony's jingle bells (decision 0113), like the skis: once Winter Derby's Gold has been handed over (a save
            // that already had it gets the visit the next time it's on the map), Ella walks up to you, once, with a
            // harness with jingle bells for the pony. It opens Cross-country. Playing as Ella, Alyssa gets off the pony and
            // walks up, then gets back on. Last of the visits, so never two at once.
            auto bells_news_on_arrival = [&]() __attribute__((noinline)) {
                if(! progress::intro_seen() || progress::awarded_tier(GAME_HORSE) < progress::TIER_GOLD ||
                   progress::bells_visit_done())
                {
                    return;
                }

                // Adam's lines: three before the gift, one after it ("[n]": you).
                constexpr const char* from_ella[4][2] = {
                    { "Gold in the Winter Derby?!", "The pony won't stop bragging." },
                    { "The arena's too small for you", "two now. Try Cross-country!" },
                    { "Here, I made her a harness.", "It has jingle bells on it!" },
                    { "Go on, make some noise!", "She loves it!" },
                };
                constexpr const char* from_ella_to_kids[4][2] = {
                    { "Mom told me you got the Gold.", "I'm not jealous. At all." },
                    { "The arena's too easy now.", "Go try Cross-country." },
                    { "I made these bells for her.", "You can borrow them. BORROW." },
                    { "If you lose one, [n],", "you're grooming her." },
                };
                constexpr const char* from_alyssa[4][2] = {
                    { "Gold?! But I'M the rider!", "You just brush her!" },
                    { "Okay, that was really good.", "Try Cross-country next!" },
                    { "I made her jingle bells.", "They're off Mom's tree. Shh!" },
                    { "If Mom asks, the bells were", "Aiden's idea." },
                };
                int you = player_character();
                bool me = you == chr::ELLA;
                const char* const (*lines)[2] = me ? from_alyssa : (KIDS & only(you)) ? from_ella_to_kids : from_ella;
                scripted = true;
                npc* n = me ? rider : groomer;
                bn::string<16> label = name_label(me ? chr::ALYSSA : chr::ELLA);
                AUDIT_SCENE("bells")
                SB_EV("bells walk-up: ", n ? character_name(n->character) : "nobody");
                world_cell home = n ? world_cell{ n->x, n->y } : world_cell{ 0, 0 };
                bool can_come = n && (! me || rider_way_down(home));

                if(can_come && me)
                {
                    rider_hops(*n, home, true);
                }

                bool reached = can_come && fisher_walks_to_you(*n, with_you("", "! Wait up!"));

                if(reached)
                {
                    idle(6);
                    SB_SHOT("bells_walkup");
                }

                auto bells_line = [&](int i) {
                    message(label, with_name(lines[i][0], you), with_name(lines[i][1], you));
                };

                bells_line(0);
                bells_line(1);
                bells_line(2);
                progress::give_bells();
                clear_info();

                {
                    bn::sprite_ptr prize = bn::sprite_items::world_fx.create_sprite(pos_x, pos_y - 8, BELLS_FRAME);
                    prize.set_camera(camera);
                    prize.set_bg_priority(1);
                    prize.set_z_order(-1);
                    player.set_tiles(player_item.tiles_item(), FRAME_CHEER);
                    player.set_horizontal_flip(false);
                    play_jingle(bn::music_items::jingle_record);
                    sfx(bn::sound_items::sfx_bells);

                    for(int rise = 0; rise <= 24; ++rise)
                    {
                        prize.set_position(pos_x, pos_y - 8 - rise);
                        idle(1);
                    }

                    sfx(bn::sound_items::sfx_record);
                    SB_SHOT("bells_given");
                    twinkle_at(prize.x(), prize.y(), 48);
                    message("You got jingle bells!", "Cross-country is open:", "ride as far as you can!");
                }

                play_music(bn::music_items::map_song);
                face_player(reached ? direction_towards(cell_x, cell_y, n->x, n->y) : DIR_DOWN);
                bells_line(3);

                if(can_come)
                {
                    npc* who[2] = { n, nullptr };
                    cell_path paths[2];

                    if(! (n->x == home.x && n->y == home.y) &&
                       find_path(n->x, n->y, home.x, home.y, fisher_can_walk, paths[0]))
                    {
                        walk_npcs(who, paths, true);
                    }

                    put_guide(*n, home.x, home.y);

                    if(me)
                    {
                        rider_hops(*n, home, false);
                    }
                }

                SB_EV("bells walk-up done");
                update_news();
                scripted = false;
            };

            // Facing the trophy over the igloo's door once it's up: the igloo's top row under the trophy (from the
            // right, at the fisher's side, or from the path above), or any cell of the igloo's bottom row: from the
            // cell above the fisher (facing left), or from the shore below it (facing up; round 9, decision 0057: the
            // doorway faces down). v0.6.1 round 2: the igloo moved up a row and the cooler sits below its right end,
            // so the igloo is its own rectangle (world_igloo_*), not "everything blocked left of the fisher".
            auto trophy_cell = [&](int x, int y) {
                if(! igloo_trophy || x < world_igloo_x || x >= world_igloo_x + world_igloo_w || y < world_igloo_y ||
                   y >= world_igloo_y + world_igloo_h)
                {
                    return false;
                }

                if(y == world_igloo_y + world_igloo_h - 1)
                {
                    return true;
                }

                return y == world_igloo_trophy.y / CELL && bn::abs(x * CELL + CELL / 2 - world_igloo_trophy.x) <= CELL;
            };

            // Its plaque: who brought the King back first, and their helper (the igloo's fisher for them).
            auto read_plaque = [&]() {
                clear_info();
                sfx(bn::sound_items::sfx_select);
                int catcher = progress::king_trophy_catcher();
                bn::string<48> by("Caught by ");

                if(catcher >= 0)
                {
                    by.append(character_name(catcher));
                    int helper = npc_role_filler(npc_role::IGLOO_FISHER, catcher);

                    if(helper >= 0 && helper != catcher)
                    {
                        by.append(" and ");
                        by.append(character_name(helper));
                    }

                    by.append("!");
                }

                int caught = progress::king_caught_count();
                bn::string<48> fun;

                if(caught > 1)
                {
                    fun = "Caught ";
                    fun.append(to_text(caught));
                    fun.append(" times so far!");
                }
                else
                {
                    fun = "Biggest fish in the world!";
                }

                SB_EV("igloo trophy plaque, catcher ", catcher, ", caught ", caught);
                message("KING OF THE POND", catcher >= 0 ? bn::string_view(by) : bn::string_view(), fun);
            };

            // Talking to the fisher (A, facing them). The lines rotate each time.
            auto talk_to_igloo = [&](npc& n) {
                bool stood_in = npc_role_stood_in(npc_role::IGLOO_FISHER, player_character());
                int turn = g_igloo_turn++ % 3;
                fisher_faces_you(n);

                auto line = [&](const bn::string_view& line1, const bn::string_view& line2) {
                    fisher_line(n, line1, line2);
                };

                // Billy and Lillian have a line for each other, before the usual talk. Not before the scene with the bait.
                if(progress::king_caught_count() > 0 || progress::has_king_bait() ||
                   progress::earned_tier(GAME_FISHING) < progress::TIER_GOLD)
                {
                    say_own_line(n.character);
                }

                if(progress::king_caught_count() > 0)
                {
                    // Someone caught him: the fisher can't believe it (the fishing cutscene has them run in to help).
                    // If you weren't the first to catch him, they name who was (the plaque's catcher), and who helped.
                    int catcher = progress::king_trophy_catcher();
                    bool you_did = catcher < 0 || catcher == player_character();

                    if(turn == 0 && ! you_did && ! (stood_in && catcher == n.character))
                    {
                        bn::string<48> who(catcher == n.character ? "I" : character_name(catcher));
                        who.append(" caught the KING!");
                        line(who, stood_in ? "After all these years!" : "I still can't believe it!");
                    }
                    else if(turn == 1 && ! you_did && catcher == n.character && stood_in)
                    {
                        line("You helped me reel him in!", "We make a great team!");
                    }
                    else if(turn == 1 && ! you_did)
                    {
                        // (Billy's own catch: Lillian helped him, and she may be you.)
                        int partner = catcher == n.character ? npc_role_filler(npc_role::IGLOO_FISHER, catcher) : catcher;
                        bn::string<48> who(stood_in || partner == player_character() ? "You" : character_name(partner));
                        who.append(" and ");
                        who.append(stood_in ? character_name(catcher) : "I");
                        who.append(" reeled him in!");
                        stood_in ? line(who, "You make a great team!") : line(who, "Best day of my whole life!");
                    }
                    else if(turn == 0)
                    {
                        stood_in ? line(with_you("", catcher == n.character ? ", we caught the KING!" :
                                                                              ", you caught the KING!"), "After all these years!")
                                 : line("You caught the KING OF THE", "POND! I still can't believe it!");
                    }
                    else if(turn == 1)
                    {
                        stood_in ? line("I helped you reel him in!", "We make a great team!")
                                 : line("We reeled him in together!", "Best day of my whole life!");
                    }
                    else
                    {
                        int caught = progress::king_caught_count();
                        bn::string<48> times("Caught the King: ");
                        times.append(to_text(caught));
                        times.append(caught == 1 ? " time!" : " times!");
                        line(times, caught == 1 ? (you_did ? "Can you catch him again?" : "Can you catch him too?") :
                                                  "He keeps coming back!");
                    }

                    // The trophy over the igloo's door (decisions 0026 and 0037): the fisher shows it off.
                    if(turn == 0 && igloo_trophy)
                    {
                        stood_in ? line(with_you("Look up, ", you_did ? "! Your King" : "! The King"),
                                        "hangs right over your door!")
                                 : line("See him over my door? Best", "trophy in the whole park!");
                    }
                }
                else if(progress::has_king_bait())
                {
                    // Hunting the King: short lines about him and the bait (never how to catch him).
                    if(turn == 0)
                    {
                        stood_in ? line(with_you("Still after the King, ", "?"), "Your golden bait's ready!")
                                 : line("Got my golden bait on your", "hook? The King's out there!");
                    }
                    else if(turn == 1)
                    {
                        stood_in ? line("I felt a big THUMP under", "the ice. Was that him?!")
                                 : line("Some nights I hear him bump", "the ice. THUMP! Big fella!");
                    }
                    else
                    {
                        stood_in ? line("When you catch him, I'll", "cheer the loudest. Promise!")
                                 : line("He's sneaky, that King. But", "I bet you'll get him!");
                    }
                }
                else if(progress::earned_tier(GAME_FISHING) >= progress::TIER_GOLD)
                {
                    // The Gold, and they couldn't walk up to you: the legend and the bait now.
                    fisher_gives_bait(n);
                }
                else
                {
                    // Before the Gold: the King of the Pond is a mystery.
                    if(turn == 0)
                    {
                        if(stood_in)
                        {
                            line("Mind if I fish here?", "Any sign of the King?");     // (right after her own line for Billy)
                        }
                        else
                        {
                            line("Shh! Something HUGE swims", "under this ice. Really!");
                            line("I call him the King of the", "Pond. Nobody's caught him!");
                        }
                    }
                    else if(turn == 1)
                    {
                        stood_in ? line("Get Gold at Ice Fishing, and", "you'll be ready for the King!")
                                 : line("Win Gold at Ice Fishing and", "I'll tell you my secret!");
                    }
                    else
                    {
                        stood_in ? line("Careful on the ice, Billy!", "You slide till you hit a rock.")
                                 : line("The ice is slippery: you slide", "until something stops you!");
                    }
                }

                fisher_fishes(n);
            };

            // --- talking to the cats. A cat stays where it is for a talk, looking at you.
            auto cat_settles = [&](int k, int pose) {
                cat_state& cat = cats[k];
                end_heart();
                place_cat_sprite(cat, world_x(cat.x), world_y(cat.y) + 8);
                cat.left = pos_x < cat.sprite.x() || (pos_x == cat.sprite.x() && cat.left);
                cat.sprite.set_horizontal_flip(cat.left);
                cat.pose = pose;
                cat.timer = 60;
                cat.goal_x = -1;        // (it stays with you a moment instead of walking off)
                cat.butt_x = 0;
                cat.butt_y = 0;
                cat.shown = cat_pose_frame(k);
                set_cat_frame(k, cat.shown);

                if(k == easton)
                {
                    easton_does = easton_job::NONE;
                }
            };

            // In a scene: the cat goes to the cell (x, y) beside it, `lift` pixels into the air on the way (0: it walks).
            auto cat_goes = [&](int k, int x, int y, int lift) {
                cat_state& cat = cats[k];
                bn::fixed from_x = cat.sprite.x(), from_y = cat.sprite.y();
                int frames = lift ? 12 : 16;
                int pose = cat.pose;
                cat.x = x;
                cat.y = y;

                for(int i = 1; i <= frames; ++i)
                {
                    bn::fixed p = bn::fixed(i) / frames;
                    cat.pose = lift ? pose : CAT_WALK + (i / CAT_STRIDE) % 2;
                    place_cat_sprite(cat, from_x + (world_x(x) - from_x) * p,
                                     from_y + (world_y(y) + 8 - from_y) * p - lift * 4 * p * (1 - p));
                    idle(1);
                }

                cat.pose = pose;
            };

            // A heart (world_fx 1) floats up over the cat while it does `frames` frames of what it's doing. With `butts`,
            // it's Easton pushing his head at you, a nudge every 20 frames.
            auto cat_loves_you = [&](int k, int frames, int butts, int hearts) {
                cat_state& cat = cats[k];
                constexpr int push[20] = { 0, 1, 1, 2, 3, 3, 3, 2, 2, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
                int dx = bn::clamp(cell_x - cat.x, -1, 1), dy = bn::clamp(cell_y - cat.y, -1, 1);
                int each = frames / bn::max(hearts, 1);

                for(int i = 0; i < frames; ++i)
                {
                    int p = i < butts * 20 ? push[i % 20] : 0;

                    if(butts)
                    {
                        place_cat_sprite(cat, world_x(cat.x) + dx * p, world_y(cat.y) + 8 + dy * p);

                        if(i % 20 == 4 && i < butts * 20)
                        {
                            sfx(bn::sound_items::sfx_bump);
                        }
                    }

                    if(hearts)
                    {
                        int h = bn::min(i / each, hearts - 1);

                        if(i == 0)
                        {
                            take_effect(1);
                        }

                        effect.set_position(world_x(cat.x) + (h % 2 ? 6 : hearts > 1 ? -4 : 0),
                                            world_y(cat.y) - 8 - (i - h * each) / 3);
                    }

                    idle(1);
                }

                effect.set_visible(false);
            };

            // The cell one step further from you than the cat, if it can back off there (else its own cell).
            auto cat_behind = [&](int k) {
                const cat_state& cat = cats[k];
                int x = cat.x + bn::clamp(cat.x - cell_x, -1, 1), y = cat.y + bn::clamp(cat.y - cell_y, -1, 1);
                return cat_fits(x, y, k) ? world_cell{ x, y } : world_cell{ cat.x, cat.y };
            };

            // You jump back a cell from a cat, if there's room (else on the spot). The effect sprite goes after `effect_frames`.
            auto jump_back = [&](int dx, int dy, int effect_frames) {
                int bx = cell_x + dx, by = cell_y + dy;
                bool room = ! blocked(bx, by) && cat_fits(bx, by, -1);      // (no ice, doormat, present or cat)

                if(room)
                {
                    cell_x = bx;
                    cell_y = by;
                }

                for(int i = 1; i <= 16; ++i)
                {
                    if(room)
                    {
                        pos_x += dx;
                        pos_y += dy;
                    }

                    player.set_position(pos_x, pos_y - i * (16 - i) / 8);
                    sort_sprite(player, is_behind_something(pos_x, pos_y));
                    bn::fixed_point moved = place_camera();
                    camera_moved += moved;

                    if(effect_frames)
                    {
                        effect.set_visible(i < effect_frames);
                    }

                    idle(1);
                }

                return room;
            };

            // Cheng is allergic to cats (decision 0073), and they love him for it: he sneezes himself back a step, and the
            // cat comes after him.
            auto cheng_sneezes = [&](int k) {
                cat_state& cat = cats[k];
                cat_settles(k, CAT_SIT);
                const char* name = cat_names[k == easton ? LILLIANS_CATS : k];
                int old_x = cell_x, old_y = cell_y;
                int dx = bn::clamp(cell_x - cat.x, -1, 1), dy = bn::clamp(cell_y - cat.y, -1, 1);

                for(int i = 0; i < 32; ++i)         // ah... ah...
                {
                    player.set_y(pos_y - (i % 16 < 8 ? 0 : 1 + i / 16));
                    idle(1);
                }

                sfx(bn::sound_items::sfx_whoosh);   // CHOO!
                take_effect(61);
                effect.set_position(pos_x - dx * 8, pos_y - dy * 4);

                bool room = jump_back(dx, dy, 10);

                if(room && cat_fits(old_x, old_y, k))
                {
                    cat_goes(k, old_x, old_y, 0);
                }

                cat.pose = CAT_PURR;
                cat_loves_you(k, 40, 0, 1);
                bn::string<40> line1(name);
                bn::string<40> line2;

                switch(g_sneeze_turn++ % 3)
                {
                case 0:
                    line1.append(" wants to be petted.");
                    line2.append("They always pick Cheng!");
                    break;

                case 1:
                    line1.append(" wants a hug.");
                    line2.append("Cheng wants a tissue.");
                    break;

                default:
                    line1 = "The more he sneezes, the more";
                    line2.append(name);
                    line2.append(" loves him.");
                    break;
                }

                SB_EV("living town: Cheng sneezes at ", name, " at ", cat.x, ",", cat.y, " from ", cell_x, ",", cell_y);
                message("Cheng: Ah... ah... ACHOO!", line1, line2);
                cat.timer = 60;
            };

            // Could you see all of Easton on (x, y)? Nobody and nothing right below him, and not under a roof or a tree.
            auto easton_shows = [&](int x, int y) {
                return ! solid_tile(layout_at(x, y + 1)) && ! npc_at(x, y + 1) && ! player_on(x, y + 1) &&
                       ! pony_near(x, y + 1) && ! is_behind_something(world_x(x), world_y(y));
            };

            // Easton walks to the nearest cell where you can see all of him: right by you if he can, or with `to_you` only
            // there. He stays if he's on one.
            auto easton_comes_out = [&](bool to_you) {
                cat_state& cat = cats[easton];
                int now = bn::abs(cat.x - cell_x) + bn::abs(cat.y - cell_y);

                if(easton_shows(cat.x, cat.y) && (! to_you || now == 1))
                {
                    return;
                }

                auto walkable = [&](int x, int y) { return cat_fits(x, y, easton) && ! player_on(x, y); };
                cell_path best, path;
                int best_score = 100;

                for(int y = cell_y - 2; y <= cell_y + 2; ++y)
                {
                    for(int x = cell_x - 2; x <= cell_x + 2; ++x)
                    {
                        int away = bn::abs(x - cell_x) + bn::abs(y - cell_y);

                        if(away <= (to_you ? 1 : 2) && walkable(x, y) && easton_shows(x, y) && ! mover_coming(x, y) &&
                           find_path(cat.x, cat.y, x, y, walkable, path) && path.length <= 6)
                        {
                            int score = path.length + (away == 1 ? 0 : 2);

                            if(score < best_score)
                            {
                                best_score = score;
                                best = path;
                            }
                        }
                    }
                }

                if(best_score < 100)
                {
                    for(int k = 0; k < best.length; ++k)
                    {
                        cat.left = best.x[k] < cat.x || (best.x[k] == cat.x && cat.left);
                        cat_goes(easton, best.x[k], best.y[k], 0);
                    }

                    cat.left = pos_x < cat.sprite.x() || (pos_x == cat.sprite.x() && cat.left);
                    cat.pose = CAT_SIT;
                }
            };

            // Billy gives Easton a fish: from his hand to the ground in front of Easton's nose (he backs up a step for it if
            // Billy is right there), he sniffs it and eats it, and comes to Billy. Nobody and nothing is ever over the fish
            // or under it (decision 0079). With no room anywhere it goes right to his mouth.
            auto easton_gets_fish = [&](bool sniffs) {
                easton_comes_out(false);
                cat_state& cat = cats[easton];

                if(cat.y == cell_y && bn::abs(cat.x - cell_x) == 1)
                {
                    world_cell back = cat_behind(easton);

                    if(easton_shows(back.x, back.y) && ! (back.x == cat.x && back.y == cat.y))
                    {
                        cat.pose = CAT_SIT;
                        cat_goes(easton, back.x, back.y, 0);
                    }
                }

                // (room for the fish on that side of him? Off to Billy's side he tries the other one too)
                auto free_side = [&](int side) {
                    int x = cat.x + side;
                    return cat_fits(x, cat.y, -1) && ! player_on(x, cat.y) && easton_shows(x, cat.y);
                };

                if(cat.x == cell_x && ! free_side(cat.left ? -1 : 1) && free_side(cat.left ? 1 : -1))
                {
                    cat.left = ! cat.left;
                }

                int side = cat.left ? -1 : 1;
                int dx = bn::clamp(cat.x - cell_x, -1, 1), dy = cat.x == cell_x ? bn::clamp(cat.y - cell_y, -1, 1) : 0;
                bool room = free_side(side);
                bool seen = easton_shows(cat.x, cat.y);     // (nowhere to go: he catches it over your head)
                bn::fixed from_x = pos_x + dx * 10, from_y = pos_y + (dy < 0 ? -20 : dy > 0 ? 18 : 4);
                bn::fixed to_x = cat.sprite.x() + side * (room ? 16 : seen ? 2 : 0);
                bn::fixed to_y = cat.sprite.y() + (seen ? 4 : -18);     // (its belly on the ground by his feet)
                face_player(dx < 0 ? DIR_LEFT : dx > 0 ? DIR_RIGHT : dy < 0 ? DIR_UP : DIR_DOWN);
                cat.pose = CAT_SIT;
                take_effect(FISH_FRAME);
                effect.set_horizontal_flip(side > 0);       // (head first)
                sfx(bn::sound_items::sfx_whoosh);

                for(int i = 0; i <= 20; ++i)
                {
                    bn::fixed p = bn::fixed(i) / 20;
                    effect.set_position(from_x + (to_x - from_x) * p, from_y + (to_y - from_y) * p - 40 * p * (1 - p));
                    idle(1);
                }

                if(sniffs)
                {
                    cat.pose = EASTON_SNIFF;
                    idle(50);
                }

                cat.pose = EASTON_NIBBLE;
                SB_SHOT("easton_fish");
                idle(12);

                for(int bite = 0; bite < 2; ++bite)
                {
                    sfx(bn::sound_items::sfx_chomp);
                    effect.set_tiles(bn::sprite_items::world_fx.tiles_item(), FISH_FRAME + 1);
                    effect.set_visible(bite < 1);
                    idle(24);
                }

                effect.set_visible(false);
                effect.set_horizontal_flip(false);
                SB_EV("easton: ate Billy's fish");
                cat.pose = CAT_SIT;
                easton_comes_out(true);
            };

            // You pressed A on his belly: CHOMP! You jump back a step, and he rolls back up (and still likes you, if he did).
            auto easton_bites = [&]() {
                cat_state& cat = cats[easton];
                int me = player_character();
                int dx = bn::clamp(cell_x - cat.x, -1, 1), dy = bn::clamp(cell_y - cat.y, -1, 1);
                cat_settles(easton, EASTON_BITE);

                for(int i = 1; i <= 4; ++i)     // (a little pounce)
                {
                    place_cat_sprite(cat, world_x(cat.x) + dx * i, world_y(cat.y) + 8 + dy * i - (i == 2 || i == 3 ? 3 : 1));
                    idle(1);
                }

                sfx(bn::sound_items::sfx_chomp);
                jump_back(dx, dy, 0);
                SB_SHOT("easton_bite");
                place_cat_sprite(cat, world_x(cat.x), world_y(cat.y) + 8);
                idle(14);
                SB_EV("easton: bites ", character_name(me));

                if(me == chr::BILLY || me == chr::CHENG)
                {
                    const char* const* line = me == chr::BILLY ? easton_bite_billy_lines : easton_bite_cheng_lines;
                    message("CHOMP! Easton bites you!", line[0], line[1]);
                }
                else
                {
                    const char* const* line = easton_bite_lines[g_easton_bites++ % 3];
                    message(line[0], line[1]);
                }

                cat.pose = me == chr::BILLY && ! progress::easton_fish_given() ? CAT_SIT : CAT_PURR;
                cat.timer = 120;
            };

            // Easton (decision 0073). Who you are decides what he does: his family (Aiden, Ella, Alyssa) get a headbutt,
            // Adam and Charly a big one, Bo, Lillian and Cherry a sniff the first time, and Billy a hiss until he's had a
            // fish.
            auto talk_to_easton = [&]() {
                cat_state& cat = cats[easton];
                int me = player_character();
                int turn = g_easton_turn++ % 3;
                constexpr bn::string_view fish_choices[] = { "Yes", "No" };
                cat_settles(easton, CAT_SIT);
                SB_EV("easton: ", character_name(me), " talks to him, turn ", turn, " met ", int(progress::easton_met(me)),
                      " fish ", int(progress::easton_fish_given()));

                auto hisses = [&]() {
                    world_cell back = cat_behind(easton);
                    cat.pose = EASTON_HISS;
                    sfx(bn::sound_items::sfx_hurt);
                    cat_goes(easton, back.x, back.y, 6);
                };

                if(me == chr::BILLY && ! progress::easton_fish_given())
                {
                    // He doesn't like Billy: never had a fish from him, or Billy said No since (`ex`: they were friends).
                    bool ex = progress::easton_met(me);
                    const char* const* hurt = ex ? easton_ex_lines[turn] : easton_billy_lines[turn];
                    world_cell from = { cat.x, cat.y };
                    hisses();
                    message(ex ? "Easton: Hsss! (He remembers.)" : "Easton: Hssssss!");
                    message("Billy:", hurt[0], hurt[1]);

                    if(ask(ex ? "Say sorry with a fish?" : "Give him a fish?",
                           ex ? "It worked last time." : "You always have one on you.", "", fish_choices, 1) != 0)
                    {
                        const char* const* no = ex ? easton_ex_no_lines[turn] : easton_billy_no_lines[turn];
                        message(no[0], no[1]);
                        cat.timer = 90;
                        return;
                    }

                    easton_gets_fish(true);
                    progress::set_easton_fish_given();
                    progress::set_easton_met(me);

                    if(bn::abs(cat.x - cell_x) + bn::abs(cat.y - cell_y) > 1 && cat_fits(from.x, from.y, easton) &&
                       bn::abs(cat.x - from.x) + bn::abs(cat.y - from.y) == 1)
                    {
                        cat_goes(easton, from.x, from.y, 0);    // (no room beside you: back where he was)
                    }

                    cat.pose = EASTON_BUTT;
                    cat_loves_you(easton, 60, 2, 1);

                    if(ex)
                    {
                        message(easton_won_back_lines[turn][0], easton_won_back_lines[turn][1]);
                    }
                    else
                    {
                        message("Bonk! Easton headbutts you!", "One fish, and you're friends.");
                    }
                }
                else if(me == chr::BILLY)
                {
                    cat.pose = EASTON_BUTT;
                    cat_loves_you(easton, 40, 2, 0);
                    cat.pose = CAT_SIT;
                    idle(1);
                    message(easton_more_fish_lines[turn][0], easton_more_fish_lines[turn][1]);

                    if(ask("Give him another fish?", "There's always one more.", "", fish_choices, 1) != 0)
                    {
                        // No?! Back to hissing (saved), until the next fish.
                        progress::set_easton_fish_given(false);
                        SB_EV("easton: offended");
                        hisses();
                        message(easton_offended_lines[turn][0], easton_offended_lines[turn][1]);
                        message("Billy:", easton_offended_billy_lines[turn][0], easton_offended_billy_lines[turn][1]);
                        cat.timer = 90;
                        return;
                    }

                    easton_gets_fish(false);
                    cat.pose = CAT_PURR;
                    cat_loves_you(easton, 45, 0, 1);
                    message(easton_ate_lines[turn][0], easton_ate_lines[turn][1]);
                }
                else if(me == chr::ADAM || me == chr::CHARLY)
                {
                    g_easton_greeted |= 1 << me;        // (said hello: no need to run up to you any more)
                    cat.pose = EASTON_BUTT;
                    cat_loves_you(easton, 66, 3, 2);
                    cat.pose = CAT_PURR;
                    idle(1);
                    message(easton_old_friend_lines[turn][0], easton_old_friend_lines[turn][1]);
                }
                else if(me == chr::AIDEN || me == chr::ELLA || me == chr::ALYSSA)
                {
                    cat.pose = EASTON_BUTT;
                    cat_loves_you(easton, 45, 2, 1);
                    cat.pose = CAT_PURR;
                    idle(1);
                    message(easton_family_lines[turn][0], easton_family_lines[turn][1]);
                }
                else if(! progress::easton_met(me))
                {
                    world_cell from = { cat.x, cat.y };
                    world_cell back = cat_behind(easton);
                    sfx(bn::sound_items::sfx_select);
                    cat_goes(easton, back.x, back.y, back.x == from.x && back.y == from.y ? 4 : 0);
                    message("Easton backs up a step.", "He doesn't know you yet.");

                    if(cat.x != from.x || cat.y != from.y)
                    {
                        cat_goes(easton, from.x, from.y, 0);
                    }

                    cat.pose = EASTON_SNIFF;
                    cat.left = pos_x < cat.sprite.x() || (pos_x == cat.sprite.x() && cat.left);
                    idle(50);
                    progress::set_easton_met(me);
                    message("Sniff, sniff... Easton smells", "your hand. You smell OK!");
                    cat.pose = CAT_PURR;
                }
                else
                {
                    cat.pose = EASTON_BUTT;
                    cat_loves_you(easton, 45, 2, 1);
                    cat.pose = CAT_PURR;
                    idle(1);
                    message(easton_friend_lines[turn][0], easton_friend_lines[turn][1]);
                }

                if(cat.pose == EASTON_BUTT)
                {
                    cat.pose = CAT_PURR;
                }

                cat.timer = 60;
            };

            // You're Lillian and give Pepper a treat: you crouch beside her and hold it out, she eats it, and you pet her (as
            // Lillian does on her own: cat_time_tick()). Your crouch faces sideways, so Pepper comes to your side first.
            auto give_treat = [&](int k) {
                cat_state& cat = cats[k];
                int old_dir = dir;

                for(int side = -1; side <= 1 && cat.y != cell_y; side += 2)
                {
                    if(cat_fits(cell_x + side, cell_y, k))
                    {
                        cat_goes(k, cell_x + side, cell_y, 0);
                    }
                }

                bool beside = cat.y == cell_y;
                int side = cat.x < cell_x ? -1 : 1;
                constexpr int EAT = 80, PET = 84;

                if(beside)
                {
                    player.set_horizontal_flip(side < 0);
                }

                for(int i = 0; i < EAT + PET; ++i)
                {
                    bool eats = i < EAT;

                    if(beside)
                    {
                        player.set_tiles(player_item.tiles_item(), LILLIAN_CAT_FRAME + (eats ? 2 : ((i - EAT) / 14) % 2));
                        player.set_position(pos_x + side * (eats ? 2 : 4), pos_y + 1);
                        cat.left = eats ? side > 0 : side < 0;      // (her mouth at the treat, then her head under your hand)
                    }

                    cat.pose = ! eats ? CAT_PURR : (i / 10) % 2 ? CAT_GROOM : CAT_WALK;

                    if(i == 20 || i == 50)
                    {
                        sfx(bn::sound_items::sfx_chomp);
                    }

                    if(i == EAT)
                    {
                        take_effect(1);
                        sfx(bn::sound_items::sfx_confirm);
                    }

                    if(! eats)
                    {
                        effect.set_position(world_x(cat.x), world_y(cat.y) - 8 - (i - EAT) / 4);
                    }

                    idle(1);
                }

                effect.set_visible(false);
                player.set_position(pos_x, pos_y);
                face_player(beside ? (side < 0 ? DIR_LEFT : DIR_RIGHT) : old_dir);
                cat.pose = CAT_PURR;
                cat.timer = 60;
                idle(1);
                SB_EV("living town: Lillian gives Pepper a treat");
                const char* const* line = pepper_treat_lines[g_treat_turn++ % 3];
                message(line[0], line[1]);
            };

            // You pat Begonia on the butt: she turns it to you and sticks it up (decision 0079). If she's above or below you,
            // she comes to your side first, so you see it.
            auto pat_butt = [&](int k) {
                cat_state& cat = cats[k];

                for(int side = -1; side <= 1 && cat.y != cell_y; side += 2)
                {
                    if(cat_fits(cell_x + side, cell_y, k) && cat_fits(cell_x + side, cat.y, k) && ! mover_coming(cell_x + side, cell_y))
                    {
                        cat.left = side < 0;
                        cat_goes(k, cell_x + side, cat.y, 0);
                        cat_goes(k, cell_x + side, cell_y, 0);
                    }
                }

                bool beside = cat.y == cell_y;
                int side = cat.x < cell_x ? -1 : 1;

                if(beside)
                {
                    face_player(side < 0 ? DIR_LEFT : DIR_RIGHT);
                    cat.left = side < 0;        // (her butt on your side)
                }

                for(int i = 0; i < 14 * 6; ++i)
                {
                    bool hand = (i / 14) % 2;
                    cat.pose = butt_pose(i);

                    if(beside)
                    {
                        // You stand still and only your arm moves (decision 0087). She backs up to your hand, a pixel
                        // up, so your hand is drawn in front of her.
                        player.set_tiles(player_item.tiles_item(), pat_frame(player_item, hand));
                        player.set_horizontal_flip(side < 0);
                        place_cat_sprite(cat, world_x(cat.x) - side * bn::min(i, PAT_NEAR), world_y(cat.y) + 7);
                    }

                    if(i % 28 == 14)
                    {
                        sfx(bn::sound_items::sfx_bump);
                    }

                    if(i == 28)
                    {
                        take_effect(1);
                    }

                    if(i >= 28)
                    {
                        effect.set_position(world_x(cat.x), world_y(cat.y) - 8 - (i - 28) / 4);
                    }

                    idle(1);
                }

                effect.set_visible(false);
                SB_SHOT("butt_pats");
                place_cat_sprite(cat, world_x(cat.x), world_y(cat.y) + 8);

                if(beside)
                {
                    face_player(side < 0 ? DIR_LEFT : DIR_RIGHT);
                }

                cat.pose = BUTT_UP;         // (more, please)
                idle(1);
            };

            // Talking to a cat: Cheng sneezes; Easton has his own ways; Pepper and Begonia shut their eyes (purring), and you
            // hear what they do (they rotate). When you're Lillian, they're yours.
            auto talk_to_cat = [&](int k) {
                clear_info();

                if(k == easton && cats[k].pose == EASTON_FLOP)
                {
                    easton_bites();
                    return;
                }

                if(player_character() == chr::CHENG)
                {
                    cheng_sneezes(k);
                    return;
                }

                if(k == easton)
                {
                    talk_to_easton();
                    return;
                }

                cat_settles(k, CAT_PURR);
                cats[k].pose = CAT_SIT;
                sfx(bn::sound_items::sfx_select);

                if(cats_follow && k == 0)
                {
                    constexpr bn::string_view treat_choices[] = { "Yes", "No" };

                    if(ask("Give Pepper a treat?", "You always have some on you.", "", treat_choices, 1) == 0)
                    {
                        give_treat(k);
                        return;
                    }
                }

                // (by the fishing hole she only gets them when the line says so)
                bool pats = k == BEGONIA && (! cats_fish || g_cat_turn % 3 == 0);

                if(pats)
                {
                    pat_butt(k);
                }

                const char* const* line = cats_fish ? cat_fishing_lines[k][g_cat_turn % 3] : cat_lines[k][g_cat_turn % 3];

                if(cats_follow && g_cat_turn % 3 == 0)
                {
                    message(line[0], line[1], k == 0 ? "She loves you most!" : "She follows you everywhere.");
                }
                else
                {
                    message(line[0], line[1]);
                }

                cats[k].pose = CAT_SIT;
                SB_EV("living town: talked to ", cat_names[k], ", turn ", g_cat_turn % 3);
                ++g_cat_turn;
            };

            // His pot of cat grass.
            auto look_at_grass = [&]() {
                clear_info();
                SB_EV("easton: the grass");
                message("Easton's grass. Someone's", "been nibbling on it.");
            };

            // What a snowball hits: where it splats (map sprite coordinates, from the middle of `on` when it hits a person
            // or an animal), and its place in the draw order (snow_state).
            struct snow_hit
            {
                bn::fixed x, y;
                int line;
                int depth = 2;
                const bn::sprite_ptr* on = nullptr;
                bool flat = false;      // on the ground: under people and behind the trees and houses, like the footprints
                bool hidden = false;    // on the back of something that hides it (the big tree, from behind)
            };

            auto hit_sprite = [&](const bn::sprite_ptr& on, const bn::fixed& x, const bn::fixed& y) {
                snow_hit hit;
                hit.x = x;
                hit.y = y;
                hit.line = on.y().integer() + 16;
                hit.on = &on;
                return hit;
            };

            // A snowball flying from (from_x, from_y) to what it hits, in a little arc, thrown by someone whose feet are on
            // `from_line`. Returns the sprite, a splat on arrival (reset `thrown` when it's gone).
            auto fly_snowball = [&](bn::fixed from_x, bn::fixed from_y, int from_line, const snow_hit& hit) {
                bn::sprite_ptr ball = bn::sprite_items::world_fx.create_sprite(from_x, from_y, 3);
                ball.set_camera(camera);
                thrown.sprite = ball;
                thrown.on = nullptr;
                bn::fixed to_x = hit.x, to_y = hit.y;

                auto aim = [&]() {      // (the pony walks on)
                    to_x = hit.on ? hit.on->x() + hit.x : hit.x;
                    to_y = hit.on ? hit.on->y() + hit.y : hit.y;
                };

                aim();
                int distance = (bn::abs(to_x - from_x) + bn::abs(to_y - from_y)).right_shift_integer();
                int frames = bn::max(6, distance / 4);
                sfx(bn::sound_items::sfx_whoosh);

                for(int i = 1; i <= frames; ++i)
                {
                    aim();
                    bn::fixed k = bn::fixed(i) / frames;
                    ball.set_position(from_x + (to_x - from_x) * k,
                                      from_y + (to_y - from_y) * k - bn::fixed(10) * k * (1 - k) * 4);

                    // Where it is over the ground: along its way, then (right by what it hits) in front of that.
                    int left = ((bn::abs(to_x - from_x) + bn::abs(to_y - from_y)) * (1 - k)).integer();
                    thrown.line = ! hit.hidden && left < (hit.on ? 16 : 9) ? hit.line :
                                to_x != from_x ? from_line : from_line + ((hit.line - from_line) * k).integer();

                    // Straight up or down, it leaves the thrower on the far or the near side.
                    if(to_x == from_x && thrown.line == from_line)
                    {
                        thrown.line += to_y < from_y ? -1 : 1;
                    }

                    thrown.depth = top_layer_depth(ball, 4, thrown.line);
                    idle(1);
                }

                ball.set_tiles(bn::sprite_items::world_fx.tiles_item(), 4);
                sfx(bn::sound_items::sfx_land);

                if(hit.flat)
                {
                    thrown.sprite.reset();
                    ball.set_bg_priority(PRIORITY_BEHIND);
                    ball.set_z_order(2);
                    ball.put_above();       // (the footprints)
                }
                else
                {
                    thrown.on = hit.on;
                    thrown.on_x = hit.x;
                    thrown.on_y = hit.y;
                    thrown.line = hit.line;
                    thrown.depth = hit.depth;
                }

                return ball;
            };

            // A snowball hit someone: they turn round, say something, and sometimes throw one back.
            auto snowball_hit = [&](npc& n) {
                family_stop();
                face_guide(n, direction_towards(n.x, n.y, cell_x, cell_y));

                const spoken_line* l = next_line(snowball_lines, n.character, g_last.snowball[n.character]);

                if(l)
                {
                    say_line(n.character, *l, player_character());
                }

                if(rand_range(0, 2) == 0)
                {
                    idle(10);
                    bn::sprite_ptr splat = fly_snowball(n.sprite.x(), n.sprite.y() + 2, n.sprite.y().integer() + 16,
                                                        hit_sprite(player, 0, -4));
                    player.set_tiles(player_item.tiles_item(), FRAME_CHEER);
                    player.set_horizontal_flip(false);
                    idle(24);
                    thrown = snow_state();
                    splat.set_visible(false);
                    face_player(direction_towards(cell_x, cell_y, n.x, n.y));

                    if(n.character == chr::CHARLY && player_character() == chr::ADAM && ! same_text(l->line[0], NICE_THROW))
                    {
                        message(name_label(chr::CHARLY), "Take a photo of THAT.");
                    }

                    say_line(player_character(), *next_line(hit_back_lines, NOBODY, g_last.hit_back), n.character);
                }

                face_guide(n, DIR_DOWN);
            };

#ifdef SBT_MAP_SPLAT_SWEEP
            // The splat sweep (decision 0109): what was hit, with the splat's BG priority and z order, and one shot of each
            // place a splat can be (each person and animal from each side, each spot of world_splats, some on the ground).
            unsigned char splat_seen[world_rows * world_columns] = {};

            auto splat_sweep_shot = [&](const char* what, int last_x, int last_y, const bn::sprite_ptr& splat) {
                bool thing = same_text(what, "thing") || same_text(what, "reindeer");
                bool ground = same_text(what, "ground");
                unsigned char& seen = splat_seen[last_y * world_columns + last_x];
                int bit = 1 << (dir == DIR_DOWN ? 0 : dir == DIR_UP ? (last_y == cell_y ? 4 : 1) : dir == DIR_LEFT ? 2 : 3);
                bool first = ! (seen & (ground ? 32 : bit));
                seen |= ground ? 32 : bit;
                idle(2);

                if(first)
                {
                    BN_LOG("SHOT splat_", what, "_", dir == DIR_DOWN ? "d" : dir == DIR_UP ? "u" : dir == DIR_LEFT ? "l" : "r",
                           thing && last_y == cell_y && dir == DIR_UP ? "2" : "", "_", last_x, "_", last_y, "_at_",
                           (splat.x() - cam_x).integer() + 120, "_", (splat.y() - cam_y).integer() + 80);
                    idle(1);
                }

                BN_LOG("EV splat ", cell_x, ",", cell_y, " dir ", dir, " ", what, " ", last_x, ",", last_y, " priority ",
                       splat.bg_priority(), " z ", splat.z_order());
            };
#endif

            // Press A with nothing in front of you: throw a snowball up to 4 cells ahead. It stops at the first
            // person or solid thing, else it lands on the snow.
            auto throw_snowball = [&]() {
                clear_info();
                int dx = dir == DIR_LEFT ? -1 : dir == DIR_RIGHT ? 1 : 0;
                int dy = dir == DIR_UP ? -1 : dir == DIR_DOWN ? 1 : 0;
                int last_x = cell_x, last_y = cell_y;       // the last free cell it flies over
                npc* target = nullptr;
                char wall = 0;

                for(int distance = 1; distance <= 4; ++distance)
                {
                    int x = cell_x + dx * distance;
                    int y = cell_y + dy * distance;

                    if(npc* n = npc_at(x, y))
                    {
                        target = n;
                        break;
                    }

                    if(pony_covers(x, y))
                    {
                        wall = 'H';     // (the pony: decision 0051)
                        break;
                    }

                    if(solid_tile(layout_at(x, y)))
                    {
                        wall = reindeer_yard_cell(x, y) ? 'R' : layout_at(x, y);
                        break;
                    }

                    last_x = x;
                    last_y = y;
                }

                snow_hit hit;

                if(target)
                {
                    settle(*target);
                    hit = hit_sprite(target->sprite, 0, target == rider ? 3 : -2);     // (the face: she sits lower)
                }
                else if(wall == 'H')
                {
                    // The near end of the pony, or the part above or below you (over your own head when it's right there).
                    bn::fixed side = world_x(last_x + dx) - horse.x();
                    hit = hit_sprite(horse, bn::max(bn::fixed(-9), bn::min(side, bn::fixed(9))),
                                     dy < 0 && last_y == cell_y ? -4 : 2);
                }
                else if(wall)
                {
                    // On the face of the thing it hit, where depth_audit.py found a good spot (splat_spots()).
                    int way = dy > 0 ? 0 : dy == 0 ? (dx < 0 ? 2 : 3) : last_y == cell_y ? 4 : 1;
                    hit.x = world_x(last_x + dx);
                    hit.y = world_y(last_y + dy) + 8;
                    hit.line = world_y(last_y + dy).integer() + 16;

                    for(const world_splat& spot : world_splats)
                    {
                        if(spot.cell_x == last_x && spot.cell_y == last_y && spot.way == way)
                        {
                            hit.x = spot.x - HALF_MAP;
                            hit.y = spot.y - HALF_MAP;
                            hit.line = spot.line - HALF_MAP;
                            hit.depth = spot.depth & 3;
                            hit.hidden = spot.depth & 4;
                        }
                    }

                    // The reindeer are sprites in their yard: on the one it hits (the front one first).
                    for(const bn::sprite_ptr* deer : { &reindeer_b, &reindeer_a })
                    {
                        bn::fixed x = hit.x - deer->x(), y = hit.y - deer->y();

                        if(wall == 'R' && ! hit.on && bn::abs(x) < 14 && y > -12 && y < 18)
                        {
                            hit = hit_sprite(*deer, bn::max(bn::fixed(-7), bn::min(x, bn::fixed(7))),
                                             bn::max(bn::fixed(-2), bn::min(y, bn::fixed(6))));
                        }
                    }
                }
                else
                {
                    hit.x = world_x(last_x);
                    hit.y = world_y(last_y) + 10;
                    hit.line = world_y(last_y).integer() + 16;
                    hit.flat = true;
                }

                // The town keeps going while the snowball flies (Cheng jogs on, the pony walks, the cats stroll): only
                // whoever it's thrown at waits for it (Adam: Cheng stopping for every throw made no sense).
                town_live = true;
                town_hold = target;
                player.set_tiles(player_item.tiles_item(), stand_frame(dir) + 1);
                bn::sprite_ptr splat = fly_snowball(pos_x + dx * 6, pos_y + 2, pos_y.integer() + 16, hit);
                player.set_tiles(player_item.tiles_item(), stand_frame(dir));
#ifdef SBT_MAP_SPLAT_SWEEP
                splat_sweep_shot(target ? character_name(target->character) : wall == 'H' ? "pony" : wall == 'R' ? "reindeer" :
                                 wall ? "thing" : "ground", last_x, last_y, splat);
                town_live = false;
                town_hold = nullptr;
                thrown = snow_state();
                wall = 0;       // (no talking: it would take minutes)
                target = nullptr;
#else
                idle(target ? 12 : 30);
                town_live = false;
                town_hold = nullptr;
                thrown = snow_state();
#endif
                splat.set_visible(false);

                if(target)
                {
                    snowball_hit(*target);
                }
                else if(wall == 'H')
                {
                    message("Pony:", "Neigh?! She shakes the snow", "off her mane and stares.");
                }
                else if(wall == 'R')
                {
                    message("The reindeer sniffs the snow.", "Not a carrot... Snort!");
                }
            };

            // --- the town reacts to you (decision 0072). Adam: when you walk up to something you can press A on, the world
            // itself should show it, not an icon: people and animals look at you and do a small hop, things give one
            // glint like the doormats'.

            // What A does, standing on (x, y) facing `d`: the one list of everything you can press A on. The A button and
            // the reactions both go by it, so they can't disagree. NONE: A throws a snowball.
            auto target_at = [&](int x, int y, int d) -> a_target {
                if(int place = place_at(x, y); place >= 0)
                {
                    return { thing::DOORMAT, place };
                }

                int fx = x + (d == DIR_LEFT ? -1 : d == DIR_RIGHT ? 1 : 0);
                int fy = y + (d == DIR_UP ? -1 : d == DIR_DOWN ? 1 : 0);

                if(pony_covers(fx, fy))
                {
                    return { thing::PONY };
                }

                if(tree_cell(fx, fy))
                {
                    return { thing::TREE };
                }

                // (Cheng mid-stride still counts on the cell he's leaving: npc_to_talk())
                npc* n = npc_at(fx, fy);
                n = ! n && jog.move_left > 0 && jog.from_x == fx && jog.from_y == fy ? jogger : n;

                if(n)
                {
                    return { thing::PERSON, -1, n };
                }

                if(int k = cat_at(fx, fy); k >= 0 && cats[k].move_left == 0)
                {
                    return { thing::CAT, k };
                }

                if(trophy_cell(fx, fy))
                {
                    return { thing::PLAQUE };
                }

                if(bench_at(fx, fy))
                {
                    return { thing::BENCH };
                }

                if(int s = snowman_at(fx, fy); s >= 0)
                {
                    return { thing::SNOWMAN, s };
                }

                if(hay_cell(fx, fy))
                {
                    return { thing::HAY };
                }

                if(fx == world_pony_hay.x && fy == world_pony_hay.y)
                {
                    return { thing::PONY_HAY };
                }

                if(fx == world_carrot_bucket.x && fy == world_carrot_bucket.y)
                {
                    return { thing::CARROTS };
                }

                if(fx == world_easton_grass.x && fy == world_easton_grass.y)
                {
                    return { thing::GRASS };
                }

                if(reindeer_yard_cell(fx, fy))
                {
                    return { thing::REINDEER, fy > world_reindeer_yard.y0 ? 1 : 0 };
                }

                if(const char* family = d == DIR_UP ? family_door_at(fx, fy) : nullptr)
                {
                    int door = 0;

                    while(world_family_doors[door].family != family)
                    {
                        ++door;
                    }

                    return { thing::DOOR, door };
                }

                if(int p = present_at(fx, fy); p >= 0)
                {
                    return { thing::PRESENT, p };
                }

                return {};
            };

            // Where a thing glints (map pixels). Facing up, your head covers the cell in front: just over its corner.
            auto twinkle_spot = [&](const a_target& a) -> world_point {
                int x = (cell_x + (dir == DIR_LEFT ? -1 : dir == DIR_RIGHT ? 1 : 0)) * CELL + CELL / 2;
                int y = (cell_y + (dir == DIR_UP ? -1 : dir == DIR_DOWN ? 1 : 0)) * CELL + CELL / 2;
                bool up = dir == DIR_UP;

                switch(a.what)
                {
                case thing::TREE:
                    // (well inside the branches: beside them it looked like it was on a guide's head)
                    return { x + (up ? 4 : x < world_tree_front.x * CELL ? 13 :
                                  x > (world_tree_front.x + 1) * CELL ? -13 : 4), y - (up ? 20 : 7) };

                case thing::PLAQUE:
                    return { world_igloo_trophy.x + 6, world_igloo_trophy.y + 1 };

                case thing::DOOR:
                    return { world_family_doors[a.index].x * CELL + CELL / 2, y - 10 };

                case thing::SNOWMAN:
                    return { x + 3, y - 14 };

                case thing::PONY_HAY:
                case thing::PRESENT:        // (its corner, against the snow: gold doesn't show on a yellow box)
                    return { x + (dir == DIR_LEFT ? -6 : 6), y - 7 };

                default:
                    return { x + (up ? 6 : 0), y - (up ? 8 : 0) };
                }
            };

            // Lifts whoever reacted `lift` pixels off the ground. The walk loop puts them down (0) at the top of every frame,
            // before anything looks at where they stand.
            auto react_lift = [&](int lift) {
                int up = lift - react.lift;
                react.lift = lift;

                if(up == 0)
                {
                    return;
                }

                if(react.to.who)
                {
                    react.to.who->sprite.set_y(react.to.who->sprite.y() - up);
                }
                else if(react.to.what == thing::CAT)
                {
                    cats[react.to.index].sprite.set_y(cats[react.to.index].sprite.y() - up);
                }
                else if(react.to.what == thing::REINDEER)
                {
                    bn::sprite_ptr& deer = react.to.index == 1 ? reindeer_b : reindeer_a;
                    deer.set_y(deer.y() - up);
                }
                else if(react.to.what == thing::PONY)
                {
                    horse.set_y(horse.y() - up);

                    if(rider)
                    {
                        rider->sprite.set_y(rider->sprite.y() - up);
                    }
                }
            };

            // They go back to what they were doing: Cheng, Ella and Aiden on their next tick, everyone else faces down again
            // like after a talk (and Cherry's and Bo's ticks put the knitting and the paddle back).
            auto react_done = [&]() {
                react_lift(0);

                if(react.looking)
                {
                    react.looking = false;

                    if(npc* n = react.to.who)
                    {
                        if(n != jogger && n != groomer && n != builder)
                        {
                            face_guide(*n, DIR_DOWN);
                        }

                        knit_shown = -1;

                        if(n->spot < world_npc_spot_count && spot_role(n->spot) == npc_role::IGLOO_FISHER)
                        {
                            fisher_fishes(*n);
                            fish_bite = 0;      // (a bite under way got away)
                            fish_wait = 120;
                        }
                    }
                    else if(react.to.what == thing::PONY)
                    {
                        pony_stopped = false;
                        horse_override = -1;
                    }
                }
            };

            // Once a frame in the walk loop, after the town has moved and been sorted (so the hop never changes anyone's
            // cell or draw order). `standing`: your step is finished and you aren't starting another one.
            auto react_tick = [&](bool standing) {
                constexpr int hop[11] = { 0, 0, 1, 2, 3, 3, 3, 2, 1, 0, 0 };
                constexpr int LOOK_FRAMES = 90;     // Cheng, the pony and the cats look this long, then go on their way
                a_target a = standing ? target_at(cell_x, cell_y, dir) : a_target();

                if(! (a == react.to))
                {
                    react_done();
                    react.to = a;
                    react.age = -1;
                    bool alive = a.who || a.what == thing::PONY || a.what == thing::CAT || a.what == thing::REINDEER;
                    react.looking = alive;

                    if(! alive && a.what != thing::NONE && a.what != thing::DOORMAT)    // (doormats have their own glint)
                    {
                        world_point spot = twinkle_spot(a);
                        start_twinkle(spot.x, spot.y);
                        sfx(bn::sound_items::sfx_glint, GLINT_VOLUME);      // (decision 0084)
                        ++react.twinkles;
                        SB_EV("react twinkle ", int(a.what), " at ", spot.x, ",", spot.y);
                    }
                }

                if(! react.looking || (a.who == jogger && a.who && jog.move_left > 0))
                {
                    return;     // (Cheng finishes his stride first)
                }

                if(++react.age == 0)
                {
                    ++react.hops;
                    SB_EV("react hop ", a.who ? character_name(a.who->character) : a.what == thing::PONY ? "pony" :
                                        a.what == thing::CAT ? cat_name(a.index) : "reindeer");
                }

                if(react.age > LOOK_FRAMES && ((a.who && a.who == jogger) || a.what == thing::CAT ||
                                               (a.what == thing::PONY && rider)))
                {
                    react_done();
                    return;
                }

                if(npc* n = a.who)
                {
                    face_guide(*n, direction_towards(n->x, n->y, cell_x, cell_y));

                    if(igloo_rod && n->spot < world_npc_spot_count && spot_role(n->spot) == npc_role::IGLOO_FISHER)
                    {
                        igloo_rod->set_visible(false);      // (it only fits facing the hole)
                    }

                    // The paddle and the brush go away with the turn, not a frame later (their ticks keep them away).
                    if(n == bouncer)
                    {
                        bo_paddle.reset();
                        bo_ball.reset();
                    }
                    else if(n == groomer && brush)
                    {
                        brush->set_visible(false);
                    }
                }
                else if(a.what == thing::CAT)
                {
                    cat_state& cat = cats[a.index];

                    if(easton_busy(a.index))
                    {
                        react_lift(0);
                        return;
                    }

                    // (On his back he stays there, belly up: it's a trap, decision 0079.)
                    if(a.index == easton && cat.pose == EASTON_FLOP)
                    {
                        return;
                    }

                    // (Easton doesn't just look at Billy until he's had his fish: decision 0073)
                    bool hisses = a.index == easton && player_character() == chr::BILLY && ! progress::easton_fish_given();
                    cat.shown = -1;
                    set_cat_frame(a.index, cat_base(a.index) + (hisses ? EASTON_HISS : CAT_SIT));
                    cat.sprite.set_horizontal_flip(pos_x == cat.sprite.x() ? cat.left : pos_x < cat.sprite.x());
                }
                else if(a.what == thing::PONY)
                {
                    pony_stopped = true;
                    horse_override = 0;     // (head up)

                    if(rider)
                    {
                        rider->sprite.set_horizontal_flip(pony_x > player.x());     // (as when she talks)
                    }
                }

                react_lift(hop[bn::min(react.age, 10)]);
            };

#ifdef SB_DEV
            // --- dev ROM: the map overlay (dev menu > Tools > Debug > Map overlay). Pooled 8x8 marker
            // sprites (world_markers: the shared world palette, so no palette of its own) on the cells around
            // you, refreshed when you step onto a new cell: doormats, the townsfolk / guide / present spots, solid
            // cells close by, and the corners of the occlusion boxes (world_objects: the base line a person must
            // be below to be drawn in front). Same sort layer as the "!" bubbles (BG priority 1, z -1).
            const bool overlay_on = dev::map_overlay_enabled();
            constexpr int OVERLAY_MAX = 32;
            constexpr int MARK_SOLID = 0, MARK_DOOR = 1, MARK_NPC = 2, MARK_GUIDE = 3, MARK_PRESENT = 4,
                          MARK_CORNER = 5;
            bn::vector<bn::sprite_ptr, OVERLAY_MAX> overlay;
            int overlay_x = -1, overlay_y = -1;
            bool overlay_logged = false;

            auto refresh_overlay = [&]() {
                if(! overlay_on || (cell_x == overlay_x && cell_y == overlay_y))
                {
                    return;
                }

                overlay_x = cell_x;
                overlay_y = cell_y;
                int used = 0;

                // (x, y): the marker's centre in map pixels (0..511).
                auto mark = [&](int x, int y, int frame, bool flip) {
                    if(used >= OVERLAY_MAX)
                    {
                        return;
                    }

                    if(used < overlay.size())
                    {
                        bn::sprite_ptr& sprite = overlay[used];
                        sprite.set_tiles(bn::sprite_items::world_markers.tiles_item(), frame);
                        sprite.set_position(x - HALF_MAP, y - HALF_MAP);
                        sprite.set_visible(true);
                        sprite.set_horizontal_flip(flip);
                    }
                    else
                    {
                        bn::sprite_ptr sprite = bn::sprite_items::world_markers.create_sprite(x - HALF_MAP, y - HALF_MAP, frame);
                        sprite.set_camera(camera);
                        sprite.set_bg_priority(1);
                        sprite.set_z_order(-1);
                        sprite.set_horizontal_flip(flip);
                        overlay.push_back(sprite);
                    }

                    ++used;
                };

                int x0 = cell_x - 7, x1 = cell_x + 7, y0 = cell_y - 5, y1 = cell_y + 4;      // about one screen
                auto in_view = [&](int x, int y) { return x >= x0 && x <= x1 && y >= y0 && y <= y1; };
                auto mark_cell = [&](int x, int y, int frame) { mark(x * CELL + CELL / 2, y * CELL + CELL / 2, frame, false); };

                for(int y = y0; y <= y1; ++y)
                {
                    for(int x = x0; x <= x1; ++x)
                    {
                        if(place_at(x, y) >= 0)
                        {
                            mark_cell(x, y, MARK_DOOR);
                        }
                    }
                }

                for(const world_cell& spot : world_guide_spots)
                {
                    if(in_view(spot.x, spot.y))
                    {
                        mark_cell(spot.x, spot.y, MARK_GUIDE);
                    }
                }

                for(const world_npc_spot& spot : world_npc_spots)
                {
                    if(in_view(spot.x, spot.y))
                    {
                        mark_cell(spot.x, spot.y, MARK_NPC);
                    }
                }

                for(const world_cell& spot : world_present_spots)
                {
                    if(in_view(spot.x, spot.y))
                    {
                        mark_cell(spot.x, spot.y, MARK_PRESENT);
                    }
                }

                // Solid cells, nearest first (rings 1..2 around you).
                for(int r = 1; r <= 2; ++r)
                {
                    for(int y = cell_y - r; y <= cell_y + r; ++y)
                    {
                        for(int x = cell_x - r; x <= cell_x + r; ++x)
                        {
                            if(bn::max(bn::abs(x - cell_x), bn::abs(y - cell_y)) == r && solid_tile(layout_at(x, y)))
                            {
                                mark_cell(x, y, MARK_SOLID);
                            }
                        }
                    }
                }

                // Occlusion boxes: an L at each end of the base line.
                for(const world_object& o : world_objects)
                {
                    if(o.x1 >= x0 * CELL && o.x0 < (x1 + 1) * CELL && o.base >= y0 * CELL && o.base < (y1 + 1) * CELL)
                    {
                        mark(o.x0 + 4, o.base - 4, MARK_CORNER, false);
                        mark(o.x1 - 3, o.base - 4, MARK_CORNER, true);
                    }
                }

                for(int i = used; i < overlay.size(); ++i)
                {
                    overlay[i].set_visible(false);
                }

                if(! overlay_logged)
                {
                    overlay_logged = true;
                    SB_EV("dev overlay on, ", used, " markers");
                }
            };

            // --- dev ROM: the auto tour's map side (see "auto tour" above): runs once per frame of the map loop,
            // just before its update(), and says which buttons the next frame has.
            auto tour_walkable = [&](int x, int y) {
                return ! blocked(x, y) && layout_at(x, y) != '~' && present_at(x, y) < 0;
            };

            // Steps from every cell to (tx, ty) over tour_walkable cells (255 = no way).
            auto tour_plan = [&](int tx, int ty) {
                constexpr int cells = world_columns * world_rows;
                short queue[cells];
                int head = 0, tail = 0;

                for(unsigned char& d : tour::dist)
                {
                    d = 255;
                }

                tour::dist[ty * world_columns + tx] = 0;
                queue[tail++] = short(ty * world_columns + tx);

                while(head < tail)
                {
                    int cell = queue[head++];
                    int x = cell % world_columns;
                    int y = cell / world_columns;

                    for(int d = 0; d < 4; ++d)
                    {
                        int nx = x + (d == DIR_LEFT ? -1 : d == DIR_RIGHT ? 1 : 0);
                        int ny = y + (d == DIR_UP ? -1 : d == DIR_DOWN ? 1 : 0);

                        if(nx < 0 || ny < 0 || nx >= world_columns || ny >= world_rows)
                        {
                            continue;
                        }

                        int next_cell = ny * world_columns + nx;

                        if(tour::dist[next_cell] == 255 && tour_walkable(nx, ny))
                        {
                            tour::dist[next_cell] = static_cast<unsigned char>(bn::min(254, tour::dist[cell] + 1));
                            queue[tail++] = short(next_cell);
                        }
                    }
                }
            };

            auto tour_tick = [&]() {
                using namespace tour;

                if(! g.active)
                {
                    return;
                }

                g.last_map_tick = g.frame;
                g.away_warned = false;

                if(queue_running())
                {
                    return;         // the key script has the buttons
                }

                if(g.step >= STEP_COUNT)
                {
                    SB_EV("dev tour summary: ", g.done_steps, "/", STEP_COUNT, " steps ok, ", g.stuck, " stuck, ",
                          g.frame, " frames, ", g.map_builds, " map builds");
                    SB_SHOT("tour_done");
                    SB_EV("dev tour done");
                    stop();
                    return;
                }

                const step_def& s = steps[g.step];
                auto say_key = [&](unsigned keys) {
                    g.map_keys = keys;
                    g.map_keys_set = true;
                };

                if(g.now == AWAY)
                {
                    // The script took us off the map (a game, a screen): this is the first frame back.
                    if(g.map_builds == g.builds_at_action)
                    {
                        fail("never left the map");
                    }
                    else if(g.want_scene && ! g.saw_scene)
                    {
                        BN_LOG("CHECK FAIL tour stuck ", s.name, " never reached scene ", g.want_scene);
                        ++g.stuck;
                        next_step(false);
                    }
                    else if(s.what == HIGH_SCORES && g_dev_high_scores_details == g.details_at_action)
                    {
                        fail("high scores details never opened");
                    }
                    else
                    {
                        SB_EV("dev tour step ", g.step, " ", s.name, " back on the map");
                        next_step(true);
                    }

                    return;
                }

                if(g.now == QUEUED)
                {
                    // An in-map script (settings) has finished: did the screen really open?
                    if(! g.queued_counter || *g.queued_counter == g.queued_at_action)
                    {
                        fail("settings never opened");
                    }
                    else
                    {
                        next_step(true);
                    }

                    return;
                }

                if(g.frame - g.leg_start > LEG_FRAMES)
                {
                    fail(g.now == SLIDE ? "sliding" : "walking");
                    return;
                }

                if(g.now == SLIDE)
                {
                    if(sliding && ! g.slid)
                    {
                        g.slid = true;
                        SB_SHOT(s.shot);
                    }
                    else if(! sliding && move_left == 0 && world_ice_moves[g.ice_move])
                    {
                        // Stopped: the puzzle's next slide.
                        new_queue();
                        push(ice_move_key(g.ice_move++), 1);
                        run_queue();
                        return;
                    }
                    else if(! sliding && move_left == 0)
                    {
                        bool found = progress::present_found(dev::scenario_present(dev::scenario::ICE));
                        SB_EV("dev tour step ", g.step, " ", s.name, " slid to ", cell_x, ",", cell_y,
                              found ? ", ice present found" : ", ice present NOT found");
                        SB_CHECK(g.slid, "tour ice no slide");
                        SB_CHECK(found, "tour ice present not found after ", g.ice_move, " slides");
                        next_step(g.slid && found);
                    }

                    say_key(0);
                    return;
                }

                if(move_left > 0 || sliding)
                {
                    say_key(sliding ? 0 : KEY_B | dir_key(dir));      // keep running
                    return;
                }

                // `scene`: the devlog scene the step must reach while away (checked when back on the map).
                auto start_away = [&](const char* scene) {
                    run_queue();
                    g.now = AWAY;
                    g.builds_at_action = g.map_builds;
                    g.want_scene = scene;
                    g.saw_scene = false;
                };

                // Screens from the Start menu (start_menu_item: Dev, Ornaments, High scores, Change character,
                // Settings, Close).
                auto start_menu = [&](int item) {
                    new_queue();
                    push(KEY_START, 1);
                    push(0, 24);

                    for(int i = 0; i < item; ++i)
                    {
                        push(KEY_DOWN, 1);
                        push(0, 8);
                    }

                    push(KEY_A, 1);
                };

                // After B on one of those screens: the map comes back with the Start menu open. B closes it.
                auto close_start_menu = [&]() {
                    push(0, 240);
                    push(0, 1, "tour_menu_again");
                    push(KEY_B, 1);
                    push(0, 20);
                };

                // Start > Settings, then its item `item` (settings_item: Save & Exit, Title Screen, Credits, Reset
                // story, Back).
                auto settings_item = [&](int item) {
                    start_menu(START_MENU_SETTINGS);
                    push(0, 30);

                    for(int i = 0; i < item; ++i)
                    {
                        push(KEY_DOWN, 1);
                        push(0, 8);
                    }

                    push(KEY_A, 1);
                };

                // The save files (A: the file being played), then character select (A keeps the same player) and back to
                // the map.
                auto through_files = [&]() {
                    push(KEY_A, 1);
                    push(0, 70);
                    push(KEY_A, 1);
                    push(0, 30);
                };

                // The title (START skips its photo, START again), then the same.
                auto through_title = [&]() {
                    push(0, 90);
                    push(KEY_START, 1);
                    push(0, 40);
                    push(0, 1, "tour_title");
                    push(0, 10);
                    push(KEY_START, 1);
                    push(0, 70);
                    through_files();
                };

                // An in-map script: done when the queue has run (QUEUED above checks `counter` went up).
                auto start_queued = [&](const int& counter) {
                    run_queue();
                    g.now = QUEUED;
                    g.queued_counter = &counter;
                    g.queued_at_action = counter;
                };

                switch(s.what)
                {
                case HIGH_SCORES:
                    // The list, then (Down, A) Ping Pong's wins, Down past Snow Dash (hidden until the skis) and Up again, Right
                    // along its row of levels (Easy, Medium, Hard; round from the last to Easy), B back to the list, B closes. The map
                    // closes for it (as for the ornament screen), so
                    // the step checks its scene and the details counter once back.
                    start_menu(START_MENU_HIGH_SCORES);
                    push(0, 50);
                    push(0, 1, s.shot);
                    push(KEY_DOWN, 1);
                    push(0, 8);
                    push(KEY_A, 1);
                    push(0, 30);
                    push(0, 1, "tour_high_scores_details");
                    push(KEY_DOWN, 1);
                    push(0, 20);
                    push(KEY_UP, 1);
                    push(0, 20);
                    push(KEY_RIGHT, 1);
                    push(0, 20);
                    push(0, 1, "tour_high_scores_modes");
                    push(0, 10);
                    push(KEY_B, 1);
                    push(0, 20);
                    push(KEY_B, 1);
                    close_start_menu();
                    g.details_at_action = g_dev_high_scores_details;
                    start_away("highscores");
                    return;

                case SETTINGS:
                    // Settings > Reset story, then "No, keep it" at the first question: nothing is reset. A shot of
                    // the Settings menu itself first.
                    start_menu(START_MENU_SETTINGS);
                    push(0, 30);
                    push(0, 1, "tour_settings_menu");
                    for(int i = 0; i < SETTINGS_RESET; ++i)
                    {
                        push(KEY_DOWN, 1);
                        push(0, 8);
                    }
                    push(KEY_A, 1);
                    push(0, 30);
                    push(0, 1, s.shot);
                    push(0, 10);
                    push(KEY_A, 1);
                    push(0, 20);
                    push(0, 1, "tour_settings_again");
                    // ... back in Settings, on Reset story: Down to Back, A. The Start menu, on Settings: B closes it.
                    push(KEY_DOWN, 1);
                    push(0, 8);
                    push(KEY_A, 1);
                    push(0, 20);
                    push(0, 1, "tour_settings_back");
                    push(KEY_B, 1);
                    push(0, 20);
                    start_queued(g_dev_settings_opened);
                    return;

                case CREDITS:
                    // Settings > Credits: the credits roll (two shots), B leaves early, back on the same cell.
                    settings_item(SETTINGS_CREDITS);
                    push(0, 240);
                    push(0, 1, s.shot);
                    push(0, 300);
                    push(0, 1, "tour_credits_later");
                    push(KEY_B, 1);
                    close_start_menu();
                    push(KEY_B, 1);     // (the first B went from Settings to the Start menu)
                    push(0, 20);
                    start_away("credits");
                    return;

                case TITLE:
                    // Settings > Title Screen, then through the title, the save files and character select.
                    settings_item(SETTINGS_TITLE);
                    through_title();
                    start_away("title");
                    return;

                case SAVE_EXIT:
                    // Settings > Save & Exit: the save files with "Saved!", then character select.
                    settings_item(SETTINGS_SAVE_EXIT);
                    push(0, 60);
                    push(0, 1, s.shot);
                    push(0, 10);
                    through_files();
                    start_away("files");
                    return;

                case ORNAMENTS:
                case CHARACTER:
                case DEVMENU:
                    start_menu(s.what == ORNAMENTS ? START_MENU_ORNAMENTS : s.what == CHARACTER ? START_MENU_CHARACTER :
                               START_MENU_DEV);
                    push(0, 110);
                    push(0, 1, s.shot);
                    push(0, 10);
                    push(KEY_B, 1);
                    close_start_menu();
                    start_away(s.what == ORNAMENTS ? "ornaments" : s.what == CHARACTER ? "charselect" : "devmenu");
                    return;

                default:
                    break;
                }

                // Walks: to a doormat, the tree, the pond's shore.
                if(g.now == START)
                {
                    if(s.what == GAME)
                    {
                        find_doormat(s.arg, g.target_x, g.target_y);
                    }
                    else if(s.what == TREE)
                    {
                        g.target_x = world_tree_front.x;
                        g.target_y = world_tree_front.y;
                    }
                    else
                    {
                        // The pond puzzle's start on the shore (make_world.py check_ice(), decision 0037): then the
                        // slides in world_ice_moves pick up the present on the ice on the way.
                        g.target_x = world_ice_start.x;
                        g.target_y = world_ice_start.y;
                        g.ice_move = 0;
                    }

                    tour_plan(g.target_x, g.target_y);
                    g.now = WALK;
                }

                if(cell_x == g.target_x && cell_y == g.target_y)
                {
                    new_queue();

                    if(s.what == GAME)
                    {
                        // A on the doormat; the game's intro shows; then B (the default) leaves it.
                        push(KEY_A, 1);
                        push(0, 110);
                        push(0, 1, s.shot);
                        push(0, 2);
                        start_away(devlog::game_scene_name(s.arg));
                    }
                    else if(s.what == TREE)
                    {
                        push(KEY_UP, 1);
                        push(0, 8);
                        push(KEY_A, 1);
                        push(0, 110);
                        push(0, 1, s.shot);
                        push(0, 10);
                        push(KEY_B, 1);
                        push(0, 30);
                        start_away("ornaments");
                    }
                    else
                    {
                        push(ice_move_key(g.ice_move++), 1);
                        run_queue();
                        g.now = SLIDE;
                    }

                    return;
                }

                int here = tour::dist[cell_y * world_columns + cell_x];
                int best_dir = -1;
                constexpr int dirs[4] = { DIR_DOWN, DIR_UP, DIR_LEFT, DIR_RIGHT };

                for(int d : dirs)
                {
                    int nx = cell_x + (d == DIR_LEFT ? -1 : d == DIR_RIGHT ? 1 : 0);
                    int ny = cell_y + (d == DIR_UP ? -1 : d == DIR_DOWN ? 1 : 0);

                    if(nx >= 0 && ny >= 0 && nx < world_columns && ny < world_rows &&
                       tour::dist[ny * world_columns + nx] < here && tour_walkable(nx, ny))
                    {
                        if(best_dir < 0 || d == dir)
                        {
                            best_dir = d;       // (straight on if that's as short)
                        }
                    }
                }

                if(best_dir < 0)
                {
                    // Not on the plan (someone in the way?): plan again once, else give up on this leg.
                    tour_plan(g.target_x, g.target_y);

                    if(tour::dist[cell_y * world_columns + cell_x] == 255)
                    {
                        fail("no path");
                    }

                    say_key(0);
                    return;
                }

                say_key(KEY_B | dir_key(best_dir));
            };
#endif

            // Back from a game with a new ornament: the guides are right there when the map fades in (one step
            // away: they walk up to you), unless there's no room around you (then they talk from the tree).
            bool handover = progress::intro_seen() && progress::pending_handover_game() >= 0;
            cell_path arrive[2];

            if(handover)
            {
                scripted = true;
                int tx[2], ty[2];
                cells_beside_player(tx, ty);

                for(int g = 0; g < 2; ++g)
                {
                    if(tx[g] < 0)
                    {
                        continue;
                    }

                    int ox = tx[g] + (tx[g] - cell_x);
                    int oy = ty[g] + (ty[g] - cell_y);
                    npc* there = npc_at(ox, oy);

                    if(guide_can_walk(ox, oy) && (! there || there == guides[g]))
                    {
                        put_guide(*guides[g], ox, oy);
                        arrive[g].length = 1;
                        arrive[g].x[0] = static_cast<signed char>(tx[g]);
                        arrive[g].y[0] = static_cast<signed char>(ty[g]);
                    }
                    else
                    {
                        put_guide(*guides[g], tx[g], ty[g]);
                        face_guide(*guides[g], direction_towards(tx[g], ty[g], cell_x, cell_y));
                    }
                }
            }

            // Every cat is already out of the way when the map opens on them.
            if(handover)
            {
                cell_set needed;
                needed.add(cell_x, cell_y);

                for(int g = 0; g < 2; ++g)
                {
                    if(guides[g] && ! at_spot(g))
                    {
                        needed.add(guides[g]->x, guides[g]->y);

                        if(arrive[g].length)
                        {
                            needed.add(arrive[g].x[0], arrive[g].y[0]);
                        }
                    }
                }

                make_way(needed, true);
            }

            // After power-on: the guides last talked about what they had handed over (an ornament still to hand
            // over has its own "!"; the handover then tells what opened, see hand_over()).
            if(g_hint_key < 0 && progress::intro_seen())
            {
                g_hint_key = progress_key(true);
                update_news();
            }

            place_camera();
            animate_animals();
            animate_extras();
            SB_DEV_ONLY(refresh_overlay();)
            play_music(bn::music_items::map_song);
            SB_SCENE("map");
            fade_in();

            // An A press seen while the map was busy before the walk loop (the dev ROM's star shot): the walk
            // loop handles it on its first free frame, as if A had been pressed then.
            [[maybe_unused]] bool queued_a = false;

#ifdef SB_DEV
            // The scenarios that are just a place to stand: their key moment is the map fading in.
            bn::string<32> dev_shot;
            int dev_shot_wait = -1;

            // The depth sweep (SCENARIO=depth): the player jumps to every cell where a person overlaps something
            // on the top layer (sb_world_layout.h world_depth_spots, from tools/art/depth_audit.py), one after
            // the other, facing down, with a screenshot each ("SHOT depth_<x>_<y>"). Spots someone stands on are
            // skipped, and the present spots (you'd pick the present up). The draw_order_map check runs at every one (sort_people()).
            int depth_spot = -1;            // >= 0: the sweep is on, at this spot
            int depth_wait = 0;             // frames until the shot
            bool depth_shot_due = false;

            // The depth sweep ends with the hidden presents (decision 0109): you on every free cell round each one, and 4, 8 and 12 px into
            // every step between those cells ("CHECK FAIL draw_order ... present" if one is drawn the wrong way round),
            // with a screenshot of each place where you overlap it ("SHOT depthp_<present>_<n>").
            auto depth_presents = [&]() {
                auto stand = [](int x, int y) {
                    return x >= 0 && y >= 0 && x < world_columns && y < world_rows && ! solid_tile(layout_at(x, y));
                };

                int shots = 0, places = 0;

                for(int i = 0; i < world_present_count; ++i)
                {
                    const world_cell& p = world_present_spots[i];

                    for(int k = 0; k < 4 * 5 * 8; ++k)
                    {
                        int x = p.x - 1 + k % 4, y = p.y - 1 + k / 4 % 5, offset = k / 20 % 4 * 4;
                        bool down = k >= 80;

                        if(! stand(x, y) || ! stand(x + (down ? 0 : offset > 0), y + (down ? offset > 0 : 0)) ||
                           npc_at(x, y) || (offset == 0 && (down || (x == p.x && y == p.y))))
                        {
                            continue;
                        }

                        cell_x = x;
                        cell_y = y;
                        pos_x = world_x(x) + (down ? 0 : offset);
                        pos_y = world_y(y) + (down ? offset : 0);
                        place_camera();
                        player.set_position(pos_x, pos_y);
                        player.set_tiles(player_item.tiles_item(), offset % 8 ? FRAME_DOWN + 1 : FRAME_DOWN);
                        sort_sprite(player, is_behind_something(pos_x, pos_y));
                        idle(1);
                        ++places;

                        if(presents[i] && bn::abs(pos_x - presents[i]->x()) < 16 && bn::abs(pos_y + 8 - presents[i]->y()) < 24)
                        {
                            BN_LOG("SHOT depthp_", i, "_", p.x, "_", p.y, "_you_", x, "_", y, down ? "_d" : "_r", offset);
                            ++shots;
                            idle(1);
                        }
                    }
                }

                SB_EV("dev depth presents done, ", places, " places, ", shots, " shots");
            };

            auto depth_tick = [&]() {
                if(depth_spot < 0)
                {
                    return;
                }

#ifdef SBT_MAP_SPLAT_SWEEP
                // SBT_MAP_SPLAT_SWEEP: a snowball from every free cell, each way, instead.
                for(int k = 0; k < world_rows * world_columns * 4; ++k)
                {
                    int x = k / 4 % world_columns, y = k / 4 / world_columns;

                    if(solid_tile(layout_at(x, y)) || npc_at(x, y) || pony_covers(x, y))
                    {
                        continue;
                    }

                    cell_x = x;
                    cell_y = y;
                    pos_x = world_x(x);
                    pos_y = world_y(y);
                    dir = k % 4;
                    place_camera();
                    player.set_position(pos_x, pos_y);
                    player.set_tiles(player_item.tiles_item(), stand_frame(dir));
                    player.set_horizontal_flip(dir == DIR_LEFT);
                    sort_sprite(player, is_behind_something(pos_x, pos_y));
                    throw_snowball();
                }

                SB_EV("splat sweep done");
                depth_spot = -1;
                return;
#endif

                if(depth_wait > 0)
                {
                    --depth_wait;
                    return;
                }

                if(depth_shot_due)
                {
                    const world_cell& spot = world_depth_spots[depth_spot];
                    BN_LOG("SHOT depth_", spot.x, "_", spot.y);
                    SB_EV("dev depth ", spot.x, ",", spot.y, player.bg_priority() == PRIORITY_BEHIND ? " behind" : " in front");
                    depth_shot_due = false;
                    ++depth_spot;
                    return;         // (the shot shows this frame: move on at the next one)
                }

                auto present_spot = [](const world_cell& spot) {
                    for(const world_cell& present : world_present_spots)
                    {
                        if(present.x == spot.x && present.y == spot.y)
                        {
                            return true;
                        }
                    }

                    return false;
                };

                while(depth_spot < world_depth_spot_count && (npc_at(world_depth_spots[depth_spot].x,
                                                                    world_depth_spots[depth_spot].y) ||
                                                             present_spot(world_depth_spots[depth_spot])))
                {
                    SB_EV("dev depth ", world_depth_spots[depth_spot].x, ",", world_depth_spots[depth_spot].y,
                          " skipped: someone or a present is there");
                    ++depth_spot;
                }

                if(depth_spot >= world_depth_spot_count)
                {
                    depth_presents();
                    SB_EV("dev depth sweep done, ", world_depth_spot_count, " spots");
                    depth_spot = -1;
                    return;
                }

                cell_x = world_depth_spots[depth_spot].x;
                cell_y = world_depth_spots[depth_spot].y;
                pos_x = world_x(cell_x);
                pos_y = world_y(cell_y);
                dir = DIR_DOWN;
                move_left = 0;
                depth_wait = 2;
                depth_shot_due = true;
            };

            // The camera tour (SCENARIO=looks): the player jumps to each of world_look_spots, facing down, and after
            // a moment (the chimney smoke is up) "SHOT look_<name>"; then "EV dev looks done".
            int look_spot = -1;             // >= 0: the tour is on, at this spot
            int look_wait = 0;

#ifdef SBT_MAP_LOOKS_TREE
            // (Round the tree instead: the pile of presents with the guides and you, living town, decision 0039.)
            constexpr int look_count = world_tree_look_spot_count;
            const world_cell* const look_spots = world_tree_look_spots;
            const char* const* const look_names = world_tree_look_names;
#else
            constexpr int look_count = world_look_spot_count;
            const world_cell* const look_spots = world_look_spots;
            const char* const* const look_names = world_look_names;
#endif

            auto look_tick = [&]() {
                if(look_spot < 0)
                {
                    return;
                }

                if(look_wait > 0)
                {
                    if(--look_wait == 0)
                    {
                        BN_LOG("SHOT look_", look_names[look_spot]);
                        ++look_spot;
                    }

                    return;
                }

                if(look_spot >= look_count)
                {
                    SB_EV("dev looks done, ", look_count, " spots");
                    look_spot = -1;
                    return;
                }

                cell_x = look_spots[look_spot].x;
                cell_y = look_spots[look_spot].y;
                pos_x = world_x(cell_x);
                pos_y = world_y(cell_y);
                dir = DIR_DOWN;
                move_left = 0;
                look_wait = 40;
            };

            if(g_dev_scenario != dev::scenario::NONE)
            {
                using dev::scenario;
                scenario s = g_dev_scenario;

                // Looks up at the star on the tree (out of sight from in front of it, let alone from a door),
                // takes the shot, looks back. A or B ends it at once, back on the player, and an A also counts
                // for the walk loop (queued_a): in postending / oldending a quick A starts the talk with the guide
                // instead of being lost during the pan.
                auto star_shot = [&](const bn::string_view& name) {
                    int home_x = cam_x.right_shift_integer();
                    int home_y = cam_y.right_shift_integer();
                    int star_x = world_tree_star.x - HALF_MAP;
                    int star_y = world_tree_star.y - HALF_MAP + 40;
                    bool skip = false;

                    auto wait_frame = [&]() {
                        idle(1);

                        if(bn::keypad::a_pressed())
                        {
                            queued_a = true;
                        }

                        skip = skip || bn::keypad::a_pressed() || bn::keypad::b_pressed();
                    };

                    for(int i = 1; i <= 24 && ! skip; ++i)
                    {
                        pan_camera(home_x + (star_x - home_x) * i / 24, home_y + (star_y - home_y) * i / 24);
                        wait_frame();
                    }

                    if(! skip)
                    {
                        SB_SHOT(name);
                    }

                    for(int i = 0; i < 50 && ! skip; ++i)
                    {
                        wait_frame();
                    }

                    for(int i = 1; i <= 24 && ! skip; ++i)
                    {
                        pan_camera(star_x + (home_x - star_x) * i / 24, star_y + (home_y - star_y) * i / 24);
                        wait_frame();
                    }

                    pan_camera(home_x, home_y);

                    if(skip)
                    {
                        SB_EV("dev scenario star shot skipped", queued_a ? " (A: talks next)" : "");
                    }
                };

                if(s == scenario::LAST_GOLD && progress::ending_seen())
                {
                    // Back from the ending: the star is on the tree.
                    SB_CHECK(ornaments.size() == GAME_COUNT + 1, "scenario lastgold ", ornaments.size(),
                             " ornaments on the tree after the ending (want ", GAME_COUNT + 1, ")");
                    SB_EV("dev scenario lastgold done: the ending was seen, star on the tree");
                    star_shot("scenario_lastgold");
                    g_dev_scenario = scenario::NONE;
                }
                else if(s == scenario::POST_ENDING || s == scenario::OLD_ENDING)
                {
                    star_shot(scenario_shot_name(s));
                    g_dev_scenario = scenario::NONE;
                }
                else if(s == scenario::ICE || s == scenario::PRESENT_LAST || s == scenario::PRESENT_ENDING || s == scenario::MEDIUM_OPENED ||
                        s == scenario::AS_ADAM || s == scenario::AS_CHARLY || s == scenario::TOUR)
                {
                    dev_shot = scenario_shot_name(s);
                    dev_shot_wait = 12;     // (a few frames into the walk loop: the doormat's info box is up)
                    g_dev_scenario = scenario::NONE;
                }
                else if(s == scenario::DEPTH)
                {
                    SB_EV("dev depth sweep start, ", world_depth_spot_count, " spots");
                    depth_spot = 0;
                    g_dev_scenario = scenario::NONE;
                }
                else if(s == scenario::IGLOO || s == scenario::KING_BAIT || s == scenario::AS_BILLY ||
                        s == scenario::KING_CAUGHT || s == scenario::KING_FRESH || s == scenario::KING_HUNT ||
                        s == scenario::PRESENTS_ALL || s == scenario::DOORS || s == scenario::EASTON)
                {
                    dev_shot = scenario_shot_name(s);
                    dev_shot_wait = 30;     // (the smoke is up)
                    g_dev_scenario = scenario::NONE;
                }
                else if(s == scenario::LOOKS)
                {
                    SB_EV("dev looks start, ", look_count, " spots");
                    look_spot = 0;
                    g_dev_scenario = scenario::NONE;
                }
                else if(s >= scenario::PLAY_FLAPPY && s <= scenario::PLAY_SNOWBALL)
                {
                    g_dev_scenario = scenario::NONE;    // (back from Play now: a normal visit, with or without a handover)
                }
                else if(! handover && progress::intro_seen())
                {
                    // A handover scenario with nothing to hand over (it can't happen: sb_dev.cpp set one up).
                    SB_CHECK(false, "scenario ", dev::scenario_name(s), " no handover at the door");
                    g_dev_scenario = scenario::NONE;
                }
            }
#endif

            if(! progress::intro_seen())
            {
                intro();
            }
            else if(handover)
            {
                AUDIT_SCENE("handover")
                walk_guides(arrive, false);
                SB_SHOT("handover_beside");
                idle(6);
                hand_over();
#ifdef SB_DEV
                if(g_dev_scenario != dev::scenario::NONE)
                {
                    // Several tiers earned in one game ("multi"): only the best one is handed over, once.
                    dev::scenario s = g_dev_scenario;
                    int game_id = dev::scenario_game(s);
                    SB_EV("dev scenario ", dev::scenario_name(s), " handed over ", g_dev_handovers, ", game ", game_id,
                          " now ", progress::awarded_tier(game_id), "/", progress::earned_tier(game_id));
                    SB_CHECK(g_dev_handovers == 1, "scenario ", dev::scenario_name(s), " ", g_dev_handovers,
                             " handovers (want 1)");
                    SB_CHECK(progress::awarded_tier(game_id) == progress::earned_tier(game_id), "scenario ",
                             dev::scenario_name(s), " awarded ", progress::awarded_tier(game_id), " earned ",
                             progress::earned_tier(game_id));

                    if(s != dev::scenario::LAST_GOLD)
                    {
                        g_dev_scenario = dev::scenario::NONE;
                    }
                }
#endif

                if(progress::ending_due())
                {
                    next = start_ending(guide_label(0), guide_label(1));
                }
                else
                {
                    guides_go_home();       // (before the ending the map just closes: they stay with you)
                }

                update_news();
                scripted = false;
            }

            if(next == action::NONE && progress::ending_due())
            {
                next = start_ending(guide_label(0), guide_label(1));
            }

            // The igloo's fisher's news (decision 0037): the King's trophy to hang, or the King bait after the fishing
            // Gold (right after its handover).
            if(next == action::NONE)
            {
                igloo_news_on_arrival();
                malong_news_on_arrival();
                malong_cheer_on_arrival();
                skis_news_on_arrival();
                bells_news_on_arrival();
            }

            // The A that closed a scene's last box (or the game's results) must not also count as "go in" (decision 0088:
            // after the King's thanks you stand on Ice Fishing's doormat, so it started the game again; a handover
            // ends on a doormat too). When the map opens, A only counts once it has been up for A_REST frames, so tapping
            // on through the last lines doesn't go in either; walking off, or A_REST_MAX frames, ends the wait.
            constexpr int A_REST = 24, A_REST_MAX = 90;
            int a_rest = A_REST, a_rest_max = A_REST_MAX;

            AUDIT_SCENE("town")
            int snowball_cooldown = 0;

#ifdef SBT_MAP_EASTON_SWEEP
            // Test switch (decision 0079): Easton on every cell of his home, you on every free side of him: his fish, then his
            // bite, each with a picture ("SHOT fish_<x>_<y>_<side>"). The script taps B to close the text boxes.
            for(int at = 0; at < world_columns * world_rows * 4; ++at)
            {
                int x = at / 4 % world_columns, y = at / 4 / world_columns, side = at % 4;
                constexpr int sides[4][3] = { { 0, 1, DIR_UP }, { 0, -1, DIR_DOWN }, { 1, 0, DIR_LEFT }, { -1, 0, DIR_RIGHT } };
                int px = x + sides[side][0], py = y + sides[side][1];
                cell_x = px;
                cell_y = py;

                if(easton_home(x, y) && cat_fits(x, y, easton) && ! blocked(px, py) && ! npc_at(px, py) && place_at(px, py) < 0)
                {
                    for(int part = 0; part < 2; ++part)
                    {
                        cell_x = px;
                        cell_y = py;
                        dir = sides[side][2];
                        pos_x = world_x(px);
                        pos_y = world_y(py);
                        player.set_position(pos_x, pos_y);
                        sort_sprite(player, is_behind_something(pos_x, pos_y));
                        face_player(dir);
                        place_camera();
                        cat_state& cat = cats[easton];
                        cat.x = x;
                        cat.y = y;
                        cat.move_left = 0;
                        cat_settles(easton, part ? EASTON_FLOP : CAT_SIT);
                        idle(2);
                        BN_LOG("EV easton sweep ", x, ",", y, " side ", side, part ? " bite" : " fish");
                        part ? easton_bites() : easton_gets_fish(false);
                    }
                }
            }

            BN_LOG("EV easton sweep done");
#endif
#if defined(SBT_MAP_SCENE_AUDIT) && SBT_MAP_SCENE_AUDIT == 2
            int audit_wait = 60;
#endif

#ifdef SBT_MAP_REACT_SWEEP
            // The reactions' check: on every free cell, facing every way, did something react exactly when A does
            // something other than throw a snowball? A is really pressed (the harness script taps B all the time to close
            // the text boxes). A mismatch is tried once more first: Cheng, the pony or a cat may have walked in between.
            int sweep_spot = 0;             // y * columns * 4 + x * 4 + dir; -1: done
            int sweep_wait = -1;            // frames since you were put there
            bool sweep_threw = false;
            bool sweep_retried = false;
            int sweep_reacted = 0, sweep_tested = 0, sweep_failed = 0, sweep_signals = 0;

            auto sweep_tick = [&]() {
                int x = (sweep_spot / 4) % world_columns, y = sweep_spot / 4 / world_columns, d = sweep_spot % 4;

                if(sweep_spot < 0 || sweep_wait++ == 12)
                {
                    queued_a = sweep_spot >= 0;

                    if(queued_a && react.twinkles + react.hops > sweep_signals)
                    {
                        BN_LOG("SHOT react_", y, "_", x, "_", d);      // (a twinkle at its biggest; a person looking at you)
                    }

                    return;
                }

                if(sweep_wait == 14)        // A was just handled
                {
                    bool signalled = react.twinkles + react.hops > sweep_signals;
                    bool mat = next == action::PLAY;
                    bool ok = mat ? ! signalled : signalled == ! sweep_threw;
                    next = action::NONE;
                    sweep_wait = -1;

                    if(! ok && ! sweep_retried)
                    {
                        sweep_retried = true;
                    }
                    else
                    {
                        SB_CHECK(ok, "react sweep ", x, ",", y, " dir ", d, signalled ? " reacts, A throws" :
                                                                                        " nothing reacts, A works");
                        ++sweep_tested;
                        sweep_reacted += signalled;
                        sweep_failed += ! ok;
                        sweep_retried = false;
                        ++sweep_spot;
                    }
                }

                if(sweep_wait >= 1)
                {
                    return;
                }

                while(sweep_spot < world_rows * world_columns * 4 &&
                      blocked((sweep_spot / 4) % world_columns, sweep_spot / 4 / world_columns))
                {
                    ++sweep_spot;
                }

                if(sweep_spot >= world_rows * world_columns * 4)
                {
                    SB_EV("react sweep done: ", sweep_tested, " tested, ", sweep_reacted, " react, ", sweep_failed, " wrong");
                    sweep_spot = -1;
                    return;
                }

                cell_x = (sweep_spot / 4) % world_columns;
                cell_y = sweep_spot / 4 / world_columns;
                pos_x = world_x(cell_x);
                pos_y = world_y(cell_y);
                dir = sweep_spot % 4;
                sliding = false;
                sweep_threw = false;
                react_done();
                react.to = a_target();
                sweep_signals = react.twinkles + react.hops;
                sweep_wait = 0;
            };
#endif

            // The Start menu, on `item`.
            auto open_start_menu = [&](int item, bool from_credits = false) {
                cats_clear_of_you();
                family_stop();      // (the menu freezes the map)
                info_place.clear();
                info_game.clear();
                info_best.clear();
                info_hint.clear();
                shown_place = -2;
                panel_clear();
                // (The dev ROM's auto tour picks these by position: START_MENU_* below.)
#ifdef SB_DEV
                constexpr bn::string_view items[] = { "Dev", "Ornaments", "High scores", "Change character",
                                                      "Settings", "Close" };
#else
                constexpr bn::string_view items[] = { "Ornaments", "High scores", "Change character",
                                                      "Settings", "Close" };
#endif
                // (Back from the credits: straight into Settings, on Credits.)
                int choice = from_credits ? int(START_MENU_SETTINGS) : menu(15, 1, items, item, true, nullptr, true);
                bool closed = false;

                // Settings opens in the same frame (no flicker). Back or B there: this menu again, on Settings. START: the map.
                while(choice == START_MENU_SETTINGS &&
                      (next = settings_menu(from_credits ? SETTINGS_CREDITS : SETTINGS_SAVE_EXIT, closed)) == action::NONE &&
                      ! closed)
                {
                    from_credits = false;
                    choice = menu(15, 1, items, START_MENU_SETTINGS, true, nullptr, true);
                }

                update();       // (frees the menu's text tiles: Butano lets them go at the next frame)

                if(choice == START_MENU_ORNAMENTS)
                {
                    next = action::ORNAMENTS;
                    next_arg = suggested_game(false);
                }
                else if(choice == START_MENU_HIGH_SCORES)
                {
                    next = action::HIGH_SCORES;     // (the map closes first: its text needs the sprites)
                }
                else if(choice == START_MENU_CHARACTER)
                {
                    next = action::CHANGE_CHARACTER;
                }
#ifdef SB_DEV
                else if(choice == START_MENU_DEV)
                {
                    next = action::DEV;     // (the map closes first: the dev menu needs the palettes)
                }
#endif

                g_menu_opened = next != action::NONE;
            };

            // B on a screen the Start menu opened: the menu again, on that item (decision 0110).
            if(int item = g_menu_return; item >= 0)
            {
                g_menu_return = -1;

                if(next == action::NONE)
                {
                    open_start_menu(item, item == START_MENU_SETTINGS);
                }
            }

            while(next == action::NONE)
            {
                bool resting = a_rest > 0 && --a_rest_max > 0 && move_left == 0;
                a_rest = ! resting ? 0 : bn::keypad::a_held() ? A_REST : a_rest - 1;
                react_lift(0);          // (a hop only shows: everything below sees them on the ground)

                // A text box or menu would freeze a twinkle (or Easton's heart): end it.
                if(bn::keypad::a_pressed() || bn::keypad::start_pressed() || queued_a)
                {
                    end_twinkle();
                    end_heart();
                }

                // --- a hidden present under your feet (also while sliding over the ice)
                if(move_left == 0)
                {
                    if(int p = present_at(cell_x, cell_y); p >= 0)
                    {
                        collect_present(p);

                        if(next != action::NONE)
                        {
                            break;      // the last present: the ending starts
                        }
                    }
                }

                // --- sliding on the ice: once you are on it you keep going until something stops you. The next
                // cell must be free: if it is ice you slide on, if it is snow or a path you step off and stop.
                if(move_left == 0 && sliding)
                {
                    int dx = dir == DIR_LEFT ? -1 : dir == DIR_RIGHT ? 1 : 0;
                    int dy = dir == DIR_UP ? -1 : dir == DIR_DOWN ? 1 : 0;

                    if(layout_at(cell_x, cell_y) == '~' && ! blocked(cell_x + dx, cell_y + dy))
                    {
                        cell_x += dx;
                        cell_y += dy;
                        move_left = CELL;
                    }
                    else
                    {
                        sliding = false;
                    }
                }

                // --- input and movement
                if(move_left == 0)
                {
                    int dx = 0, dy = 0;

                    if(bn::keypad::left_held())
                    {
                        dx = -1;
                        dir = DIR_LEFT;
                    }
                    else if(bn::keypad::right_held())
                    {
                        dx = 1;
                        dir = DIR_RIGHT;
                    }
                    else if(bn::keypad::up_held())
                    {
                        dy = -1;
                        dir = DIR_UP;
                    }
                    else if(bn::keypad::down_held())
                    {
                        dy = 1;
                        dir = DIR_DOWN;
                    }

                    if(dx || dy)
                    {
                        queued_a = false;       // (walking off: the early A no longer means "talk")

                        if(blocked(cell_x + dx, cell_y + dy))
                        {
                            if(bump_cooldown == 0)
                            {
                                sfx(bn::sound_items::sfx_bump);
                                bump_cooldown = 20;
                            }
                        }
                        else
                        {
                            // Leave a footprint behind if we are walking on fresh snow.
                            char here = layout_at(cell_x, cell_y);

                            int px = world_x(cell_x).right_shift_integer() + ((step_count & 1) ? 3 : -3) * (dx ? 0 : 1);
                            int py = world_y(cell_y).right_shift_integer() + 10 + ((step_count & 1) ? 3 : -3) * (dx ? 1 : 0);

                            if(print_on_snow(px, py) && bn::sprites::available_items_count() >= PRINT_SPARE_SPRITES)
                            {
                                if(footprints.full())
                                {
                                    footprints.erase(footprints.begin());
                                }

                                bn::sprite_ptr print = bn::sprite_items::world_prints.create_sprite(px, py, dx ? 1 : 0);
                                print.set_camera(camera);
                                print.set_bg_priority(PRIORITY_BEHIND);
                                print.set_z_order(2);
                                footprints.push_back({ print, step_count, dx != 0 });
                            }

                            sliding = here == '~' || layout_at(cell_x + dx, cell_y + dy) == '~';
                            cell_x += dx;
                            cell_y += dy;
                            move_left = CELL;
                            ++step_count;
                        }
                    }
                    else if((bn::keypad::a_pressed() && a_rest == 0) || queued_a)
                    {
                        queued_a = false;
                        cats_clear_of_you();
                        a_target a = target_at(cell_x, cell_y, dir);     // (shared with the reactions)

                        if(a.what != thing::NONE)
                        {
                            family_stop();      // (before anyone turns to you; a snowball in the air stops nobody)
                        }

                        if(a.what == thing::DOORMAT)
                        {
                            sfx(bn::sound_items::sfx_door);
                            next = action::PLAY;
                            next_arg = a.index;
                        }
                        else
                        {
                            int fx = cell_x + (dir == DIR_LEFT ? -1 : dir == DIR_RIGHT ? 1 : 0);
                            int fy = cell_y + (dir == DIR_UP ? -1 : dir == DIR_DOWN ? 1 : 0);

                            if(a.what == thing::PONY)
                            {
                                talk_to_horse();
                            }
                            else if(a.what == thing::TREE)
                            {
                                sfx(bn::sound_items::sfx_select);
                                next = action::ORNAMENTS;
                                next_arg = suggested_game(false);
                            }
                            else if(npc* n = a.what == thing::PERSON ? npc_to_talk(fx, fy) : nullptr;
                                    n && n->spot >= world_npc_spot_count)
                            {
                                clear_info();
                                bool handing_over = progress::pending_handover_game() >= 0;
                                talk_to_guide(*n);

                                if(! handing_over)
                                {
                                    cherry_hat(*n, FRAME_DOWN);
                                }
                            }
                            else if(n && spot_role(n->spot) == npc_role::IGLOO_FISHER)
                            {
                                clear_info();
                                bool had_bait = progress::has_king_bait();
                                talk_to_igloo(*n);

                                if(progress::has_king_bait() == had_bait)       // (not right after the golden bait)
                                {
                                    cherry_hat(*n, FRAME_DOWN);
                                }
                            }
                            else if(n && n == builder)
                            {
                                int face = dir == DIR_DOWN ? FRAME_UP : dir == DIR_UP ? FRAME_DOWN : FRAME_SIDE;
                                n->sprite.set_tiles(character_sprite(n->character).tiles_item(), face);
                                n->sprite.set_horizontal_flip(dir == DIR_RIGHT);
                                design_snowman(n);
                                cherry_hat(*n, face);
                            }
                            else if(n)
                            {
                                settle(*n);     // (Cheng stops jogging for a chat)
                                // Turn to face the player while talking.
                                int face = dir == DIR_DOWN ? FRAME_UP : dir == DIR_UP ? FRAME_DOWN : FRAME_SIDE;
                                n->sprite.set_tiles(character_sprite(n->character).tiles_item(), face);
                                n->sprite.set_horizontal_flip(dir == DIR_RIGHT);
                                info_place.clear();
                                info_game.clear();
                                info_best.clear();
                                info_hint.clear();
                                shown_place = -2;
                                panel_clear();
                                bn::string<24> who_line(character_name(n->character));
                                who_line.append(":");
                                int you = player_character();
                                bool says_own = true, says_tip = true;      // their own line, then their tip (decision 0111)

                                // The story comes first. Bo after Ma Long's walk-up (decision 0048): until he's beaten, a
                                // reminder; then bo_after_malong, with the golden paddle once he has it (decision 0108).
                                // After that only Cheng gets a line of his own, and nobody an invitation to play. When
                                // you're Bo, Cheng says it (decision 0075), then his own line and tip.
                                if(n->character == chr::BO && (progress::malong_beaten() || progress::malong_announced()))
                                {
                                    if(! progress::malong_beaten())
                                    {
                                        message(who_line, "Ma Long is waiting for you", "in the Rec Hall! Go get him!");
                                    }
                                    else
                                    {
                                        int turn = g_bo_turn++;
                                        bool paddle = progress::malong_cheered();
                                        const char* const* line = bo_after_malong[paddle ? turn % 3 : turn % 2 * 2];
                                        message(paddle ? bn::string_view(bo_paddle_rows[turn % 2]) : bn::string_view(who_line),
                                                line[0], line[1]);
                                    }

                                    says_own = you == chr::CHENG;
                                    says_tip = false;
                                }
                                else if(n->character == chr::CHENG && you == chr::BO && progress::malong_cheered())
                                {
                                    message(who_line, "How's the golden paddle, Bo?", "It's nice of you to lend it!");
                                }
                                else if(n->character == chr::CHENG && you == chr::BO && progress::malong_announced() &&
                                        ! progress::malong_beaten())
                                {
                                    message(who_line, "Ma Long's still waiting for", "you in the Rec Hall, Bo!");
                                }

                                // Cherry knits the player a Santa hat (decision 0058, hat team), one per character
                                // (v0.6.1): the first talk as someone gives them one, each talk after takes theirs
                                // off or puts it back on. The first talk's two boxes
                                // count as her own line, so she never says more than three.
                                if(n->character == chr::CHERRY)
                                {
                                    int me = player_character();
                                    bool given = progress::santa_hat_given(me);
                                    bool first_ever = progress::santa_hat_count() == 0;

                                    if(! given)
                                    {
                                        message(who_line, first_ever ? "I knitted you a Santa hat," :
                                                                       "I knitted you a Santa hat too,",
                                                "just like mine. Try it on!");
                                        progress::give_santa_hat(me);
                                    }
                                    else
                                    {
                                        progress::set_santa_hat_on(me, ! progress::santa_hat_on(me));
                                    }

                                    refresh_player_sprite();    // (player_item is the object it refreshes)
                                    bn::sprite_palette_ptr player_palette = player.palette();
                                    player_palette.set_colors(player_item.palette_item());   // in place: no new palette
                                    player.set_tiles(player_item.tiles_item(), stand_frame(dir));
                                    bool on = progress::santa_hat_on(me);
                                    message(who_line, ! given ? "It suits you! Talk to me if" :
                                                      on ? "Here's your Santa hat back!" : "Taking it off? I'll hold on",
                                            ! given ? "you want to take it off." :
                                                      on ? "Ho ho ho! So festive!" : "to it for you. Just ask!");
                                    says_own = given;
                                }

                                int which_tip = says_own ? say_own_line(n->character) : 0;

                                if(says_tip && which_tip >= 0)
                                {
                                    say_tip(n->character, which_tip);
                                }

                                for(const neighbour_tip& tip : neighbour_tips)
                                {
                                    if(tip.you == you && tip.who == n->character)
                                    {
                                        message(who_line, tip.line[0], tip.line[1]);
                                    }
                                }

                                cherry_hat(*n, face);
                                n->sprite.set_tiles(character_sprite(n->character).tiles_item(), FRAME_DOWN);
                                n->sprite.set_horizontal_flip(false);
                            }
                            else if(a.what == thing::CAT)
                            {
                                talk_to_cat(a.index);
                            }
                            else if(a.what == thing::PLAQUE)
                            {
                                read_plaque();
                            }
                            else if(a.what == thing::BENCH)
                            {
                                sit_on_bench(fx, fy);
                            }
                            else if(a.what == thing::SNOWMAN && a.index == AIDEN_SNOWMAN)
                            {
                                design_snowman(nullptr);
                            }
                            else if(a.what == thing::SNOWMAN)
                            {
                                change_outfit(a.index);
                            }
                            else if(a.what == thing::HAY)
                            {
                                clear_info();
                                SB_EV("hay shelter at ", fx, ",", fy);
                                message("A cozy hay shelter.", "The reindeer love a hay snack!");
                            }
                            else if(a.what == thing::PONY_HAY)
                            {
                                clear_info();
                                SB_EV("riding things: the hay");
                                message("Two bales of hay: the", "pony's winter snacks.");
                            }
                            else if(a.what == thing::CARROTS)
                            {
                                clear_info();
                                SB_EV("riding things: the carrots");
                                message("A bucket of carrots.", "The pony's favorite treat!");
                            }
                            else if(a.what == thing::GRASS)
                            {
                                look_at_grass();
                            }
                            else if(a.what == thing::REINDEER)
                            {
                                pet_reindeer(a.index);
                            }
                            else if(a.what == thing::DOOR)
                            {
                                clear_info();
                                sfx(bn::sound_items::sfx_select);
                                bn::string<40> line("The ");
                                line.append(world_family_doors[a.index].family);
                                line.append(" family's house.");
                                SB_EV("family door ", world_family_doors[a.index].family, " at ", fx, ",", fy);
                                message(line);
                            }
                            else if(a.what == thing::PRESENT)
                            {
                                collect_present(a.index);
                            }
#ifdef SBT_MAP_REACT_SWEEP
                            else if(sweep_spot >= 0)
                            {
                                sweep_threw = true;     // (the sweep only notes it: no snowball, it would take minutes)
                            }
#endif
                            else if(snowball_cooldown == 0)
                            {
                                throw_snowball();
                                snowball_cooldown = 20;
                            }
                        }
                    }
                    else if(bn::keypad::start_pressed())
                    {
                        sfx(bn::sound_items::sfx_select);
                        open_start_menu(0);
                    }
                }

                if(bump_cooldown > 0)
                {
                    --bump_cooldown;
                }

                if(snowball_cooldown > 0)
                {
                    --snowball_cooldown;
                }

                bool standing = move_left == 0 && ! sliding && next == action::NONE;

                if(move_left > 0)
                {
                    int pace = sliding ? SLIDE_SPEED * 10 : bn::keypad::b_held() ? RUN_SPEED : WALK_SPEED;

                    if(pace != step_pace || step_frames == 0)
                    {
                        // A new cell, or B pressed or let go: how many frames the rest of it takes. The part of a frame
                        // that's rounded off goes on to the next cell, so the average speed is right.
                        step_pace = pace;
                        step_owed += move_left * 1000 / pace;
                        step_frames = bn::max(1, (step_owed + 50) / 100);
                        step_owed -= step_frames * 100;
                    }

                    int speed = sliding ? bn::min(SLIDE_SPEED, move_left) : (move_left + step_frames / 2) / step_frames;
                    step_frames = speed == move_left ? 0 : bn::max(1, step_frames - 1);
                    move_left -= speed;
                    pos_x += dir == DIR_LEFT ? -speed : dir == DIR_RIGHT ? speed : 0;
                    pos_y += dir == DIR_UP ? -speed : dir == DIR_DOWN ? speed : 0;
                }

                else
                {
                    step_owed = 0;      // (standing still)
                }

                // --- player sprite
                int base = dir == DIR_DOWN ? FRAME_DOWN : dir == DIR_UP ? FRAME_UP : FRAME_SIDE;
                int frame = base;

                // One step a cell, left and right in turn, so the feet keep up with the ground at both speeds. Walking:
                // a foot out for the middle 8 px (8 frames out, 8 in); running: as soon as that and to the cell's end.
                if(move_left > (bn::keypad::b_held() ? 0 : 4) && move_left <= CELL / 2 + 4 && ! sliding)
                {
                    frame = base + 1 + (step_count & 1);
                }

                player.set_tiles(player_item.tiles_item(), frame);
                player.set_horizontal_flip(dir == DIR_LEFT);
                player.set_position(pos_x, pos_y);
                sort_sprite(player, is_behind_something(pos_x, pos_y));
                living_tick(true);
                sort_people();
#ifdef SBT_MAP_SCENE_AUDIT
                scene_audit();
#endif
                react_tick(standing);
                bn::fixed_point cam_delta = place_camera();

                // Footprints get paler, then vanish, as you walk on.
                for(int i = 0; i < footprints.size(); )
                {
                    int age = step_count - footprints[i].born;

                    if(age >= FOOTPRINT_GONE_STEPS)
                    {
                        footprints.erase(footprints.begin() + i);
                        continue;
                    }

                    int base_frame = footprints[i].wide ? 1 : 0;
                    footprints[i].sprite.set_tiles(bn::sprite_items::world_prints.tiles_item(),
                                                   age >= FOOTPRINT_FRESH_STEPS ? base_frame + 2 : base_frame);
                    ++i;
                }

                // The pony's and Cheng's prints get paler, then vanish, as time goes by.
                for(int i = 0; i < trail_prints.size(); )
                {
                    trail_print& tp = trail_prints[i];
                    int age = frame_count() - tp.born;

                    if(age >= TRAIL_GONE_FRAMES)
                    {
                        trail_prints.erase(trail_prints.begin() + i);
                        continue;
                    }

                    if(age >= TRAIL_FRESH_FRAMES && ! tp.pale)
                    {
                        tp.pale = true;
                        tp.sprite.set_tiles(bn::sprite_items::world_prints.tiles_item(),
                                            tp.frame + (tp.frame == PRINT_HOOF ? 1 : 2));
                    }

                    ++i;
                }

                // Your reflection shows under you while you are on the ice. It fades in and out, and fades away
                // where there isn't enough ice below you for it (near the shore), so it never lies on the snow.
                {
                    int feet_x = pos_x.right_shift_integer() + HALF_MAP;
                    int feet_y = pos_y.right_shift_integer() + HALF_MAP + FEET_OFFSET;
                    int target = 0;
                    bool hit_rock = false;

                    if(layout_at(feet_x / CELL, (feet_y - 1) / CELL) == '~')
                    {
                        int depth = bn::min(ice_below(feet_x - 6, feet_y, REFLECTION_HEIGHT, hit_rock),
                                            bn::min(ice_below(feet_x, feet_y, REFLECTION_HEIGHT, hit_rock),
                                                    ice_below(feet_x + 6, feet_y, REFLECTION_HEIGHT, hit_rock)));
                        // Fully shown with REFLECTION_HEIGHT pixels of ice below, gone with 8 or less.
                        target = bn::clamp((depth - 8) * REFLECTION_FADE / (REFLECTION_HEIGHT - 8), 0, REFLECTION_FADE);
                    }

                    if(hit_rock)
                    {
                        // A rock or the fishing hole is right below you: no reflection at all (fading it out
                        // would show it over the rock for a few frames).
                        reflection_level = 0;
                    }

                    reflection_level += reflection_level < target ? 1 : reflection_level > target ? -1 : 0;
                    reflection.set_visible(reflection_level > 0);

                    if(reflection_level > 0)
                    {
                        bn::blending::set_transparency_alpha(bn::fixed(0.55) * reflection_level / REFLECTION_FADE);
                        reflection.set_tiles(player_item.tiles_item(), frame);
                        reflection_mat.set_horizontal_flip(dir == DIR_LEFT);
                        reflection.set_position(pos_x, pos_y + FEET_OFFSET + REFLECTION_HEIGHT / 2);
                    }
                }

                animate_animals();
                animate_extras();

                // --- place info box
                int place = move_left == 0 ? place_at(cell_x, cell_y) : -1;

                if(move_left == 0 && place != chimed_place && next == action::NONE)
                {
                    chimed_place = place;

                    if(place >= 0)
                    {
                        sfx(bn::sound_items::sfx_doormat, DOORMAT_VOLUME);
                        SB_EV("doormat chime ", game(place).title);
                    }
                }

                if(place != shown_place && next == action::NONE)
                {
                    shown_place = place;
                    panel_clear();

                    if(place >= 0)
                    {
                        // Show the box at the bottom if the player is near the top of the screen.
                        bool bottom = pos_y - cam_y < -16;
                        int ty = bottom ? 13 : 0;
                        panel(1, ty, 28, 7);
                        int y0 = ty * 8 - 80;
                        // The game and the place each have their own line, so long names always fit (decision 0095).
                        // (Only a few text colours can be on screen at once: the GBA has just 16 sprite palettes.)
                        info_game.set(-104, y0 + 12, game(place).title, text_color::BLUE);
                        info_hint.set(104, y0 + 12, "A: Play!", text_color::DARK, align::RIGHT);
                        info_place.set(-104, y0 + 28, game(place).place, text_color::DARK);
                        bn::string<48> best("{ Best: ");

                        bn::string<40> record = best_record_text(place);
                        // The box has 208 px for the line. The long form can be wider ("Medium Clear 23.5s by
                        // Charly"): then the compact one ("Med Clear 23.5s  Charly", at most ~150 px), and only if
                        // even that is too wide, without the name. SBT_CORE_LONG_RECORDS shows the widest one.
                        constexpr int best_room = 208;

                        if(text_width(best) + text_width(record) > best_room)
                        {
                            record = best_record_text(place, true);

                            if(text_width(best) + text_width(record) > best_room)
                            {
                                drop_holder_name(record);
                            }
                        }

                        if(! record.empty())
                        {
                            best.append(record);
                        }
                        else
                        {
                            best = "{ No record yet. Be the first!";
                        }

                        info_best.set(-104, y0 + 44, best, text_color::RED);
                    }
                    else
                    {
                        info_place.clear();
                        info_game.clear();
                        info_best.clear();
                        info_hint.clear();
                    }
                }

#ifdef SB_DEV
                refresh_overlay();
                tour_tick();
                depth_tick();
                look_tick();
#ifdef SBT_MAP_REACT_SWEEP
                sweep_tick();
#endif

#if defined(SBT_MAP_SCENE_AUDIT) && SBT_MAP_SCENE_AUDIT == 2
                if(audit_wait > 0 && --audit_wait == 0)
                {
                    if(audit_run >= 0)
                    {
                        bn::string<48> shot("audit_");
                        shot.append(dev::scenario_name(audit_scenes[audit_run % audit_scene_count]));
                        shot.append("_");
                        shot.append(character_name(player_character()));
                        shot.append("_after");
                        SB_SHOT(shot);
                        update();
                    }

                    if(audit_next())
                    {
                        next = action::HIGH_SCORES;     // (any scene that closes the map; run_exit_action() skips it)
                    }
                }
#endif

                if(dev_shot_wait >= 0 && dev_shot_wait-- == 0)
                {
                    SB_SHOT(dev_shot);
                }
#endif
                snow.update(-cam_delta.x(), -cam_delta.y());
                update();
            }

            g_cell_x = cell_x;
            g_cell_y = cell_y;
            g_dir = dir;
            fade_out();
            info_place.clear();
            info_game.clear();
            info_best.clear();
            info_hint.clear();
            panel_clear();
        }

    }
    }

    void world_map_scene()
    {
#ifdef SB_DEV
        // Dev menu > Games > Play now (or -s flappy .. snowball, decision 0068): that game first, before the map
        // builds itself; the scenario stays pending, so the map then opens on the game's doormat.
        int dev_game = dev::take_play_game();

        if(dev_game >= 0)
        {
            SB_SCENE_BEGIN(devlog::game_scene_name(dev_game));
            game(dev_game).run();
            panel_clear();
            SB_SCENE_END();
            update();
        }
#endif

        action next = action::NONE;
        int next_arg = 0;
        world_map_run(next, next_arg);

#if defined(SBT_MAP_SCENE_AUDIT) && SBT_MAP_SCENE_AUDIT == 2
        if(dev::scenario_pending())
        {
            return;         // (the sweep's next scene: the map opens again)
        }
#endif

        // The map's sprites, background and stack are gone now, so the next scene has all the memory.
        run_exit_action(next, next_arg);
    }
}
