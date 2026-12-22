#pragma once

// A tap on an answer or a list row whose cursor is the game's own: Up / Down to it, then A. The game
// sometimes misses a short press (docs/BAG.md), and an A pressed blindly then took the answer it had
// just left: "No" could sell. So every step looks where the cursor really is, and A
// goes out only while it stands on the tapped row. Plugin thread; one per list (tests/answer_tap_test.cpp).

namespace OneScreen
{
    class AnswerTap
    {
    public:
        enum class Press { None, Up, Down, A };

        // `confirm` false: only move the cursor there.
        void Start(int row, bool confirm)
        {
            m_row = row;
            m_confirm = confirm;
            m_tries = 24;       // a long list, and presses the game misses
            m_wait = 0;
            m_seen = -1;
        }
        void Cancel(void) { m_row = -1; m_wait = 0; }
        bool Active(void) const { return m_row >= 0; }

        // Once a frame. `up`: the same list is still there; `cursor`: the game's, read now (-1 unknown).
        Press Step(bool up, int cursor, int count)
        {
            if (m_row < 0) return Press::None;
            if (!up || m_row >= count) { Cancel(); return Press::None; }
            if (m_wait > 0) { m_wait--; return Press::None; }
            if (cursor < 0 || cursor != m_seen)     // the same twice: not read in the middle of a move
            {
                m_seen = cursor;
                if (m_tries-- <= 0) Cancel();
                return Press::None;
            }
            m_seen = -1;
            if (cursor == m_row)
            {
                const bool take = m_confirm;
                Cancel();
                return take ? Press::A : Press::None;
            }
            if (m_tries-- <= 0) { Cancel(); return Press::None; }
            m_wait = PressFrames + 5;
            return cursor < m_row ? Press::Down : Press::Up;
        }

        static constexpr int PressFrames = 4;

    private:
        int m_row = -1, m_tries = 0, m_wait = 0, m_seen = -1;
        bool m_confirm = false;
    };
}
