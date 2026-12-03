using System.Runtime.InteropServices;

namespace KotorAcademy.Launcher;

// A dedicated PCM waveOut stream keeps the original music playing while
// SoundPlayer plays the original hover/click effects. No resampling or re-encoding.
internal sealed class BackgroundAudio : IDisposable
{
    [StructLayout(LayoutKind.Sequential, Pack = 2)]
    private struct WaveFormat
    {
        public ushort Format, Channels;
        public uint SamplesPerSecond, BytesPerSecond;
        public ushort BlockAlign, BitsPerSample, ExtraBytes;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct WaveHeader
    {
        public IntPtr Data;
        public uint Length, Recorded;
        public UIntPtr User;
        public uint Flags, Loops;
        public IntPtr Next;
        public UIntPtr Reserved;
    }

    [DllImport("winmm.dll", ExactSpelling = true)]
    private static extern uint waveOutOpen(out IntPtr handle, uint device, ref WaveFormat format, IntPtr callback, IntPtr instance, uint flags);
    [DllImport("winmm.dll", ExactSpelling = true)] private static extern uint waveOutPrepareHeader(IntPtr handle, IntPtr header, uint size);
    [DllImport("winmm.dll", ExactSpelling = true)] private static extern uint waveOutWrite(IntPtr handle, IntPtr header, uint size);
    [DllImport("winmm.dll", ExactSpelling = true)] private static extern uint waveOutReset(IntPtr handle);
    [DllImport("winmm.dll", ExactSpelling = true)] private static extern uint waveOutUnprepareHeader(IntPtr handle, IntPtr header, uint size);
    [DllImport("winmm.dll", ExactSpelling = true)] private static extern uint waveOutClose(IntPtr handle);

    private IntPtr device, header, samples;
    private bool prepared;
    private readonly uint headerSize = (uint)Marshal.SizeOf<WaveHeader>();

    public void Play()
    {
        if (device != IntPtr.Zero) return;
        try
        {
            using var source = Assets.Open("Thor110/background.wav");
            using var reader = new BinaryReader(source);
            if (reader.ReadUInt32() != 0x46464952) return; // RIFF
            _ = reader.ReadUInt32();
            if (reader.ReadUInt32() != 0x45564157) return; // WAVE
            WaveFormat format = default;
            byte[]? data = null;
            while (source.Position + 8 <= source.Length)
            {
                uint tag = reader.ReadUInt32(), size = reader.ReadUInt32();
                if (size > 4 * 1024 * 1024 || size > source.Length - source.Position) return;
                long next = source.Position + size + (size & 1);
                if (tag == 0x20746d66 && size >= 16) // fmt
                {
                    format.Format = reader.ReadUInt16(); format.Channels = reader.ReadUInt16();
                    format.SamplesPerSecond = reader.ReadUInt32(); format.BytesPerSecond = reader.ReadUInt32();
                    format.BlockAlign = reader.ReadUInt16(); format.BitsPerSample = reader.ReadUInt16();
                }
                else if (tag == 0x61746164) data = reader.ReadBytes(checked((int)size));
                source.Position = next;
            }
            if (data == null || format.Format != 1 || format.Channels != 2 || format.BitsPerSample != 16 ||
                format.BlockAlign != 4 || format.SamplesPerSecond != 22050 || data.Length % 4 != 0) return;
            if (waveOutOpen(out device, uint.MaxValue, ref format, IntPtr.Zero, IntPtr.Zero, 0) != 0) { device = IntPtr.Zero; return; }
            samples = Marshal.AllocHGlobal(data.Length); Marshal.Copy(data, 0, samples, data.Length);
            header = Marshal.AllocHGlobal(checked((int)headerSize));
            Marshal.StructureToPtr(new WaveHeader { Data = samples, Length = (uint)data.Length, Flags = 0x4 | 0x8, Loops = uint.MaxValue }, header, false);
            if (waveOutPrepareHeader(device, header, headerSize) != 0) { Dispose(); return; }
            prepared = true;
            if (waveOutWrite(device, header, headerSize) != 0) Dispose();
        }
        catch (Exception e) when (e is IOException or InvalidOperationException or OverflowException) { Dispose(); }
    }

    public void Dispose()
    {
        if (device != IntPtr.Zero)
        {
            // Never free a buffer a driver still owns. A failed reset/unprepare
            // leaves this tiny allocation until process exit instead of risking it.
            if (waveOutReset(device) != 0) return;
            if (prepared && waveOutUnprepareHeader(device, header, headerSize) != 0) return;
            if (waveOutClose(device) != 0) return;
            device = IntPtr.Zero; prepared = false;
        }
        if (header != IntPtr.Zero) { Marshal.FreeHGlobal(header); header = IntPtr.Zero; }
        if (samples != IntPtr.Zero) { Marshal.FreeHGlobal(samples); samples = IntPtr.Zero; }
    }
}
