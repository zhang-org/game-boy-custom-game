#include "sb_restart.h"

#include "bn_common.h"
#include "bn_log.h"

#include "sb_test_flags.h"

#ifndef SB_DEV
    #include "bn_assert.h"
    #include "../hw/include/bn_hw_irq.h"

    extern "C" irq_vector IRQ_VectorTable[];        // (Butano's interrupt handlers: libugba interrupts_gba.c)
#endif

// sb_restart_asm.s
struct sb_watchdog_data
{
    unsigned rom_stamp;
    volatile int frames_stuck;
    int max_frames_stuck;
    const void* stack_end;
    void (*vblank_handler)();
};

extern "C"
{
    [[noreturn]] void sb_restart_entry(int reason) __attribute__((long_call));
    unsigned sb_rom_stamp() __attribute__((long_call));
    void sb_watchdog_vblank() __attribute__((long_call));
    extern sb_watchdog_data sb_watchdog;
}

BN_DATA_EWRAM_BSS sb_watchdog_data sb_watchdog;

extern char BN_IWRAM_END;       // the end of IWRAM's variables (Butano's bn_memory uses it too)

namespace sb
{
    namespace
    {
        // The counters survive the restart in the last bytes of IWRAM, which nothing else uses: above the stacks and
        // below the BIOS's own words (0x3007FF8 and 0x3007FFC). Random after a power-on on real hardware: hence `check`.
        struct restart_record
        {
            unsigned counts;        // a byte per restart_reason: CRASH in bits 0-7, SRAM in bits 8-15 ...
            unsigned check;         // counts ^ record_key
        };

        constexpr unsigned record_key = 0x58504B31;
        constexpr int crash_healthy_frames = 20 * 60;
        constexpr int sram_healthy_frames = 5 * 60 * 60;
        [[maybe_unused]] constexpr int stuck_frames = 10 * 60;

        int g_frames_up = 0;

        volatile restart_record& record()
        {
            return *reinterpret_cast<volatile restart_record*>(0x03007FE0);
        }

        constexpr int shift_of(restart_reason reason)
        {
            return int(reason) * 8;
        }

        unsigned read_counts()
        {
            unsigned counts = record().counts;
            return (counts ^ record_key) == record().check ? counts : 0;
        }

        void write_counts(unsigned counts)
        {
            record().counts = counts;
            record().check = counts ^ record_key;
        }

#ifdef SBT_CORE_CRASH
        // Test builds only: see sb_test_flags.h.
        [[gnu::noinline]] int test_overflow()
        {
            volatile char block[256];
            block[0] = 1;

            // Into the last variables, not past them all, and there for a frame.
            if(reinterpret_cast<const volatile char*>(&block) > &BN_IWRAM_END + 64)
            {
                return test_overflow() + block[0];
            }

            while(block[0]) {}
            return 0;
        }

        void test_crash()
        {
            bool now = SBT_CORE_CRASH >= 10 && g_frames_up == SBT_CORE_CRASH;
            int keys = ~*reinterpret_cast<volatile unsigned short*>(0x04000130) & 0x3FF;

            if(keys == 0x301 || now)            // L + R + A
            {
                BN_ERROR("SBT_CORE_CRASH");
            }

            if(keys == 0x302)                   // L + R + B
            {
                BN_LOG("SB_TEST stuck");
                while(true) { asm volatile(""); }
            }

            if(keys == 0x340)                   // L + R + Up
            {
                BN_LOG("SB_TEST stack overflow ", test_overflow());
            }
        }
#endif
    }

    void restart(restart_reason reason)
    {
        sb_restart_entry(int(reason));
    }

    int restart_count(restart_reason reason)
    {
        return int((read_counts() >> shift_of(reason)) & 0xFF);
    }

    void restart_on_errors()
    {
        if(read_counts())
        {
            BN_LOG("RESTARTED crash ", restart_count(restart_reason::CRASH), " sram ",
                   restart_count(restart_reason::SRAM), " other_rom ", restart_count(restart_reason::OTHER_ROM));
        }

#ifndef SB_DEV
        bn::assert::set_callback([]() { restart(restart_reason::CRASH); });
#endif
    }

    void restart_watchdog_start()
    {
#ifndef SB_DEV
        sb_watchdog = { sb_rom_stamp(), 0, stuck_frames, &BN_IWRAM_END, IRQ_VectorTable[0] };
        IRQ_VectorTable[0] = sb_watchdog_vblank;
#endif
    }

    void restart_frame()
    {
#ifndef SB_DEV
        sb_watchdog.frames_stuck = 0;
#endif

        if(g_frames_up <= sram_healthy_frames)
        {
            ++g_frames_up;

            if(g_frames_up == crash_healthy_frames)
            {
                write_counts(read_counts() & ~0xFFu);
            }
            else if(g_frames_up == sram_healthy_frames)
            {
                write_counts(0);
            }
        }

#ifdef SBT_CORE_CRASH
        test_crash();
#endif
    }
}
