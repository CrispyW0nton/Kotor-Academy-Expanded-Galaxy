namespace KotorAcademy.Launcher.Core;

public enum NavigationAction { Previous, Next, Left, Right, Accept, Back }

// Pure input policy shared by all four XInput slots. Edges activate; only directions repeat.
public sealed class NavigationInput
{
    private int held;
    private long nextRepeat;
    public void Reset() { held = 0; nextRepeat = 0; }
    public IReadOnlyList<NavigationAction> Poll(int mask, long milliseconds)
    {
        int edges = mask & ~held;
        int directions = mask & 15;
        if ((held & 15) != directions) nextRepeat = milliseconds + 360;
        else if (directions != 0 && milliseconds >= nextRepeat)
        { edges |= directions; nextRepeat = milliseconds + 130; }
        held = mask;
        var actions = new List<NavigationAction>();
        if ((edges & 1) != 0) actions.Add(NavigationAction.Previous);
        else if ((edges & 2) != 0) actions.Add(NavigationAction.Next);
        else if ((edges & 4) != 0) actions.Add(NavigationAction.Left);
        else if ((edges & 8) != 0) actions.Add(NavigationAction.Right);
        if ((edges & 16) != 0) actions.Add(NavigationAction.Accept);
        if ((edges & 32) != 0) actions.Add(NavigationAction.Back);
        return actions;
    }
}
