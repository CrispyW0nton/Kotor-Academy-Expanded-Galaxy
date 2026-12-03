using System.Runtime.InteropServices;
using System.Windows.Threading;
using KotorAcademy.Launcher.Core;

namespace KotorAcademy.Launcher;

internal sealed class ControllerNavigation : IDisposable
{
    [StructLayout(LayoutKind.Sequential)]
    private struct State
    {
        public uint Packet;
        public ushort Buttons;
        public byte LeftTrigger, RightTrigger;
        public short LeftX, LeftY, RightX, RightY;
    }
    [DllImport("xinput1_4.dll", EntryPoint = "XInputGetState")]
    private static extern uint GetState(uint index, out State state);
    private readonly DispatcherTimer timer = new() { Interval = TimeSpan.FromMilliseconds(60) };
    private readonly NavigationInput[] policies = [new(), new(), new(), new()];
    private readonly bool[] armed = new bool[4];
    private readonly Func<bool> active;
    private readonly Action<NavigationAction> navigate;
    private bool available = true;
    public ControllerNavigation(Func<bool> active, Action<NavigationAction> navigate)
    { this.active = active; this.navigate = navigate; timer.Tick += Poll; timer.Start(); }
    private void Poll(object? sender, EventArgs e)
    {
        if (!available) return;
        try
        {
            for (uint i = 0; i < 4; i++)
            {
                if (!active() || GetState(i, out var state) != 0) { policies[i].Reset(); armed[i] = false; continue; }
                int mask = state.Buttons & 15;
                if ((state.Buttons & 0x1000) != 0) mask |= 16;
                if ((state.Buttons & 0x2000) != 0) mask |= 32;
                if (state.LeftY > 16000) mask |= 1;
                if (state.LeftY < -16000) mask |= 2;
                if (state.LeftX < -16000) mask |= 4;
                if (state.LeftX > 16000) mask |= 8;
                // Require a released controller after activation/reconnect; never accept a held A.
                if (!armed[i]) { if (mask == 0) armed[i] = true; continue; }
                foreach (var action in policies[i].Poll(mask, Environment.TickCount64)) navigate(action);
            }
        }
        catch (Exception error) when (error is DllNotFoundException or EntryPointNotFoundException)
        { available = false; timer.Stop(); }
    }
    public void Dispose() { timer.Stop(); timer.Tick -= Poll; }
}
