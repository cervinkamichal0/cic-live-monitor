// Host-only PRG oracle. No real adapter or network transport is instantiated.
using EdiabasLib;
using System.Text.Json;

sealed class Bench : EdInterfaceBase
{
    public readonly List<object> Exchanges = new();
    public byte[] Payload = new byte[128];
    public override bool IsValidInterfaceName(string n) => n == "BENCH";
    public override bool InterfaceReset() => true;
    public override bool InterfaceBoot() => true;
    public override bool TransmitData(byte[] tx, out byte[] rx)
    {
        // BMW-FAST header: short length in low six bits, otherwise length byte.
        int start = (tx[0] & 63) == 0 ? 4 : 3;
        int length = (tx[0] & 63) == 0 ? tx[3] : tx[0] & 63;
        bool legacy = tx[0] == 0xb8 && tx.Length >= 4 && tx[3] == tx.Length - 4;
        if (legacy) { start = 4; length = tx[3]; }
        byte[] q = tx.Skip(start).Take(length).ToArray();
        byte[] a;
        var raw = Environment.GetEnvironmentVariable("BENCH_RAW");
        if (!string.IsNullOrEmpty(raw)) a = Convert.FromHexString(raw);  // whole positive response, as seen in the car
        else if (q.Length >= 4 && q[0] == 0x2c && q[1] != 0x10)
            a = new byte[] { 0x6c, q[1], q[2], q[3] };
        else if (q.Length == 3 && q[0] == 0x22)
            a = new byte[] { 0x62, q[1], q[2] }.Concat(Payload).ToArray();
        else if (q.Length == 3 && q[0] == 0x19 && q[1] == 2)
            a = new byte[] { 0x59, 2, 0xff };
        else if (Environment.GetEnvironmentVariable("BENCH_GENERIC") == "1")
        {   // Positive answer echoing the service identifier, then the payload.
            int echo = q[0] == 0x2c && q.Length >= 4 && q[1] == 0x10 ? 2 :
                       q[0] == 0x22 || q[0] == 0x2c ? Math.Min(3, q.Length) : Math.Min(2, q.Length);
            if (q[0] == 0x2c && q[1] != 0x10) a = q.Take(echo).Select((v, i) => i == 0 ? (byte)(v + 0x40) : v).ToArray();
            else a = q.Take(echo).Select((v, i) => i == 0 ? (byte)(v + 0x40) : v).Concat(Payload).ToArray();
        }
        else throw new InvalidOperationException("Unmodelled request: " + Convert.ToHexString(q));
        var b = new List<byte>();
        b.Add(legacy ? (byte)0xb8 : (byte)(a.Length < 64 ? 0x80 | a.Length : 0x80));
        b.Add(tx[2]); b.Add(tx[1]);
        if (legacy || a.Length >= 64) b.Add((byte)a.Length);
        b.AddRange(a); b.Add((byte)b.Sum(v => (int)v)); rx = b.ToArray();
        Exchanges.Add(new { request = Convert.ToHexString(q), response = Convert.ToHexString(a), target = tx[1], tester = tx[2] });
        return true;
    }
    public override bool TransmitFrequent(byte[] x) => throw new NotSupportedException();
    public override bool ReceiveFrequent(out byte[] x) { x = null; return false; }
    public override bool StopFrequent() => true;
    public override bool RawData(byte[] x, out byte[] y) => throw new NotSupportedException();
    public override bool TransmitCancel(bool x) => true;
    public override bool BmwFastProtocol => true;
    public override string InterfaceType => "BENCH";
    public override uint InterfaceVersion => 1;
    public override string InterfaceName => "BENCH";
    public override byte[] KeyBytes => Array.Empty<byte>();
    public override byte[] State => Array.Empty<byte>();
    public override uint LoopTest => 0;
    public override long BatteryVoltage => 12000;
    public override long IgnitionVoltage => 12000;
    public override int? AdapterVersion => null;
    public override byte[] AdapterSerial => null;
    public override double? AdapterVoltage => null;
    public override long GetPort(uint x) => 0;
    public override void SetPort(uint x, uint y) => throw new NotSupportedException();
    public override void SetProgramVoltage(uint x) => throw new NotSupportedException();
    public override void SwitchSiRelais(uint x) => throw new NotSupportedException();
    public override bool Connected => true;
    public override bool IsEcuConnected => true;
}

static class Program
{
    static int Main(string[] args)
    {
        if (args.Length < 2) { Console.Error.WriteLine("Reference <private.prg> <job> [arguments] [payload-hex]"); return 64; }
        System.Text.Encoding.RegisterProvider(System.Text.CodePagesEncodingProvider.Instance);
        using var e = new EdiabasNet();
        using var b = new Bench();
        if (args.Length > 3) b.Payload = Convert.FromHexString(args[3]);
        e.EdInterfaceClass = b;
        e.SetConfigProperty("EcuPath", Path.GetDirectoryName(Path.GetFullPath(args[0])));
        e.SgbdFileName = Path.GetFullPath(args[0]);
        e.ArgString = args.Length > 2 ? args[2] : "";
        try
        {
            e.ExecuteJob(args[1]);
            var results = e.ResultSets.Select(s => s.ToDictionary(k => k.Key,
                k => k.Value.OpData is byte[] bytes ? (object)Convert.ToHexString(bytes) : k.Value.OpData));
            Console.WriteLine(JsonSerializer.Serialize(new { exchanges = b.Exchanges, results }));
            return 0;
        }
        catch (Exception ex)
        {
            Console.WriteLine(JsonSerializer.Serialize(new { exchanges = b.Exchanges, error = ex.Message }));
            return 1;
        }
    }
}
