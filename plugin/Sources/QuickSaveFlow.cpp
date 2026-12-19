#include "QuickSaveRules.hpp"

namespace OneScreen
{
    // From Y on: the same for both ways in. No retries: in particular never replay a
    // confirmation press.
    static std::vector<ActionStep> FromY(std::vector<ActionStep> steps)
    {
        const std::vector<ActionStep> tail = {
                StepPress(1u << 11).Guard(InScene(SceneField).With(WorldXMenu)), // Y
                StepWaitFor(InScene(SceneField).With(WorldSaveAsk), 240),
                StepPress(1u).Guard(InScene(SceneField).With(WorldSaveAsk)), // A: Yes, once
                StepWaitFor(InScene(SceneField).With(WorldSaveDone), 1800),
                // ReportDraw closes itself, normally returning straight to
                // the field. Rotom may chat next; close only a remaining X menu.
                StepWait(90),
                StepPress(ActionKeyB).SkipIf(InScene(SceneField).Without(WorldXMenu))
                    .Guard(InScene(SceneField).With(WorldXMenu)),
            };
        steps.insert(steps.end(), tail.begin(), tail.end());
        return steps;
    }

    const ActionDef &QuickSaveAction(void)
    {
        static const ActionDef def = { "quick-save", "Save the adventure through the game's own menu",
            InScene(SceneField).With(WorldSaveIdle), FromY({
                StepPress(ActionKeyX).Guard(InScene(SceneField).With(WorldSaveIdle)),
                StepWaitFor(InScene(SceneField).With(WorldXMenu), 180),
                StepWait(20),
            }) };
        return def;
    }

    const ActionDef &QuickSaveFromMenuAction(void)
    {
        // The X menu is up already (the native X menu's Save): straight to its Y.
        static const ActionDef def = { "quick-save-menu", "Save from the open X menu (its Y)",
            InScene(SceneField).With(WorldXMenu), FromY({}) };
        return def;
    }
}
