// SPDX-License-Identifier: GPL-3.0-or-later
using System;
using System.Diagnostics;
using System.IO;
using System.Windows.Forms;

internal static class Launcher
{
    [STAThread]
    private static void Main(string[] args)
    {
        try
        {
            string root = AppDomain.CurrentDomain.BaseDirectory;
            string bin = Path.Combine(root, "bin");
            string exe = "kicad.exe";
            if (args.Length == 1 && args[0] == "pcb") exe = "pcbnew.exe";
            else if (args.Length == 1 && args[0] == "sch") exe = "eeschema.exe";
            else if (args.Length != 0) throw new ArgumentException("Expected pcb, sch or no arguments.");

            var start = new ProcessStartInfo(Path.Combine(bin, exe));
            start.UseShellExecute = false;
            start.WorkingDirectory = bin;
            var env = start.EnvironmentVariables;
            foreach (string key in new[] { "KICAD_RUN_FROM_BUILD_DIR", "KICAD_STOCK_DATA_HOME",
                                           "KICAD_USE_EXTERNAL_PYTHONHOME", "PYTHONHOME", "PYTHONPATH" })
                env.Remove(key);
            env["PATH"] = bin + ";" + env["PATH"];
            env["FONTCONFIG_PATH"] = Path.Combine(root, "etc", "fonts");
            string stock = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles),
                                        "KiCad", "10.0", "share", "kicad");
            // Only supply defaults for this process and its children.
            foreach (string name in new[] { "symbols", "footprints", "3dmodels", "template" })
            {
                string key = "KICAD10_" + name.TrimEnd('s').ToUpperInvariant() + "_DIR";
                string path = Path.Combine(stock, name);
                if (String.IsNullOrEmpty(env[key]) && Directory.Exists(path)) env[key] = path;
            }
            Process.Start(start);
        }
        catch (Exception ex)
        {
            MessageBox.Show(ex.Message, "KiCad for KiGAD", MessageBoxButtons.OK, MessageBoxIcon.Error);
            Environment.ExitCode = 1;
        }
    }
}
