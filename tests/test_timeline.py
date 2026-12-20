from pathlib import Path
import fnmatch, re, unittest, os, subprocess, shutil

script = Path(__file__).resolve().parents[1] / 'tools/tda-passive/timeline.sh'
sample = """private
LogDev 06F2 CONNECTED
TDA: InstId: 0xf2, use TAS: 0
TDA: diagReqPhysical: send OK
TDA: DiagnosisChannel received
TDA: diagResponse from TGT 0x12 private
TDA: neg./unkn. response from TAS
LogDev 06F2 DISCONNECTED"""
expected = ['2 f2_connected','3 f2_selected_tas0','4 physical_local_send_ok','5 channel_activity','6 request_target_12','7 negative_or_unknown','8 f2_disconnected']

class Timeline(unittest.TestCase):
    def test_patterns(self):
        rules = re.findall(r'^ +([*].*?)\) tag=(\w+) ;;',script.read_text(),re.M)
        def classify(rows):
            result = []
            for n,row in enumerate(rows.splitlines(),1):
                for pattern,tag in rules:
                    if fnmatch.fnmatchcase(row,pattern.replace('"','')):
                        result.append(f'{n} {tag}')
                        break
            return result
        self.assertEqual(classify(sample),expected)
        self.assertEqual(classify('HSFZ ACK\nLogDev 06F0 CONNECTED'),[])
        self.assertEqual(classify('TDA: InstId: 0xF2, use TAS: 1'),['1 other_or_unknown_selection'])

    @unittest.skipUnless(os.name=='posix' and shutil.which('sh'), 'requires POSIX sh')
    def test_shell(self):
        for status in (0,1):
            src = script.read_text().replace('slog=/bin/sloginfo','slog=/bin/sh').replace(
                '"$slog" &&', "cat <<'EOF'\n" + sample + "\nEOF\n(exit %d) &&" % status)
            r=subprocess.run(['sh','-s'],input=src,text=True,capture_output=True)
            self.assertEqual(r.returncode,status,r.stderr)
            self.assertEqual(r.stdout.splitlines()[1:],expected+[f'slog_completed={1-status} matches=7'])

if __name__ == '__main__':
    unittest.main()
