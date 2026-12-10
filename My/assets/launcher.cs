using System;
using System.Diagnostics;
using System.IO;
using System.Windows.Forms;

namespace RadarGuiLauncher
{
    internal static class Program
    {
        [STAThread]
        private static void Main()
        {
            string baseDir = AppDomain.CurrentDomain.BaseDirectory;
            string appScript = Path.Combine(baseDir, "app.py");
            if (!File.Exists(appScript))
            {
                MessageBox.Show(
                    "Could not find app.py next to Radar GUI.exe.\nExpected: " + appScript,
                    "Radar GUI",
                    MessageBoxButtons.OK,
                    MessageBoxIcon.Error
                );
                return;
            }

            string pythonw = FindPythonW();
            if (pythonw == null)
            {
                MessageBox.Show(
                    "Could not locate pythonw.exe. Please ensure Python 3 is installed.",
                    "Radar GUI",
                    MessageBoxButtons.OK,
                    MessageBoxIcon.Error
                );
                return;
            }

            try
            {
                var psi = new ProcessStartInfo
                {
                    FileName = pythonw,
                    Arguments = "\"" + appScript + "\"",
                    WorkingDirectory = baseDir,
                    UseShellExecute = false,
                    CreateNoWindow = true
                };
                Process.Start(psi);
            }
            catch (Exception ex)
            {
                MessageBox.Show(
                    "Failed to launch Radar GUI:\n" + ex.Message,
                    "Radar GUI",
                    MessageBoxButtons.OK,
                    MessageBoxIcon.Error
                );
            }
        }

        private static string FindPythonW()
        {
            string pathEnv = Environment.GetEnvironmentVariable("PATH") ?? string.Empty;
            foreach (string dir in pathEnv.Split(';'))
            {
                if (string.IsNullOrWhiteSpace(dir)) continue;
                try
                {
                    string candidate = Path.Combine(dir.Trim(), "pythonw.exe");
                    if (File.Exists(candidate)) return candidate;
                }
                catch { }
            }

            string localApp = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
            string[] fallbacks =
            {
                Path.Combine(localApp, @"Programs\Python\Python313\pythonw.exe"),
                Path.Combine(localApp, @"Programs\Python\Python312\pythonw.exe"),
                Path.Combine(localApp, @"Programs\Python\Python311\pythonw.exe")
            };
            foreach (string fb in fallbacks)
            {
                if (File.Exists(fb)) return fb;
            }
            return null;
        }
    }
}
