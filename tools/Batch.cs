// Offline batch driver for the existing simulated EdiabasLib transport.
using EdiabasLib;
using System.Text.Json;

static class Batch
{
    static void Main(string[] args)
    {
        System.Text.Encoding.RegisterProvider(System.Text.CodePagesEncodingProvider.Instance);
        Environment.SetEnvironmentVariable("BENCH_GENERIC", "1");
        Environment.SetEnvironmentVariable("BENCH_RAW", null);
        using var e = new EdiabasNet();
        using var b = new Bench();
        e.EdInterfaceClass = b;
        e.SetConfigProperty("EcuPath", Path.GetDirectoryName(Path.GetFullPath(args[0])));
        e.SgbdFileName = Path.GetFullPath(args[0]);
        string line;
        while ((line = Console.ReadLine()) != null)
        {
            var fields = line.Split('\t');
            b.Exchanges.Clear();
            b.Payload = Convert.FromHexString(fields[2]);
            try
            {
                e.ArgString = fields[1];
                e.ExecuteJob(fields[0]);
                var results = e.ResultSets.Select(s => s.ToDictionary(k => k.Key,
                    k => k.Value.OpData is byte[] bytes ? (object)Convert.ToHexString(bytes) : k.Value.OpData));
                Console.WriteLine(JsonSerializer.Serialize(new { exchanges = b.Exchanges, results }));
            }
            catch (Exception ex) { Console.WriteLine(JsonSerializer.Serialize(new { error = ex.Message })); }
        }
    }
}
