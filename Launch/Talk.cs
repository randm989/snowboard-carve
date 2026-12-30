// Talk.exe: changes a level by talking about it, while the game stands still in the middle of it. For development only.
// Talk.bat makes this with the C# compiler that comes with Windows (C# up to version 5), fetches what turns speech into words,
// and starts the game with -live. How it all fits together is in BoardSim/README.md, "Changing a level by talking".
//
// The game says where the rider is and that the button is held (Source/SnowboardCarve/LiveEdit.h has the files). This records,
// has whisper.cpp write down what was said, on this computer, and hands that to one Claude Code that stays open the whole time.
// It may read the game's folder and write level files, and nothing else. The game reads a saved level by itself and says what
// is wrong with it, which goes back to Claude until the level is good.
//
//   Talk.exe [-model=opus] [-effort=low] [-quiet]
//   Talk.exe -try="words"       speaks them, writes down what it hears and stops: a check without a microphone or Claude
//   Talk.exe -ask="words"       asks that one thing as if it had been said, and stops
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Web.Script.Serialization;

static class Talk
{
	static string Root, Live, Tools;
	static string Model = "opus", Effort = "low";
	static bool Quiet;
	static readonly object Pen = new object();
	static string Shown = "";

	static int Main(string[] Arguments)
	{
		Root = Path.GetFullPath(AppDomain.CurrentDomain.BaseDirectory);
		Live = Path.Combine(Root, "Saved", "Live");
		Tools = Path.Combine(Live, "whisper");
		Directory.CreateDirectory(Live);
		string Try = null, Ask = null;
		foreach (string One in Arguments)
		{
			if (One.StartsWith("-model=")) Model = One.Substring(7);
			else if (One.StartsWith("-effort=")) Effort = One.Substring(8);
			else if (One.StartsWith("-try=")) Try = One.Substring(5);
			else if (One.StartsWith("-ask=")) Ask = One.Substring(5);
			else if (One == "-quiet") Quiet = true;
		}
		if (Try != null)
		{
			string Heard = Path.Combine(Live, "heard.wav");
			Voice.Save(Try, Heard);
			Console.WriteLine(Write(Heard));
			return 0;
		}
		bool First;
		using (Mutex Only = new Mutex(true, "Heelside-Talk", out First))
		{
			if (!First)
			{
				Console.WriteLine("It is running already.");
				return 1;
			}
			Thread Beat = new Thread(KeepSaying);
			Beat.IsBackground = true;
			Beat.Start();
			AppDomain.CurrentDomain.ProcessExit += delegate { TryTo(delegate { File.Delete(Path.Combine(Live, "say.txt")); }); };
			Say("Getting Claude ready...");
			using (Helper Claude = new Helper(Root, Model, Effort))
			{
				string Trouble;
				Claude.Ask("Read Levels/HOW-TO-MAKE-A-LEVEL.md now, all of it. Then answer with one word: Ready.", null, null, out Trouble);
				if (Trouble != null)
				{
					Say(Trouble);
					Console.WriteLine(Trouble);
					if (Ask == null) Thread.Sleep(15000);
					return 1;
				}
				Say("Ready when you are.");
				if (Ask != null)
				{
					Change(Claude, Ask);
					return 0;
				}
				Listen(Claude);
			}
		}
		return 0;
	}

	static void Listen(Helper Claude)
	{
		string Button = Path.Combine(Live, "talk"), Sound = Path.Combine(Live, "said.wav");
		while (true)
		{
			if (!File.Exists(Button))
			{
				Thread.Sleep(20);
				continue;
			}
			string Trouble = null;
			Stopwatch Held = Stopwatch.StartNew();
			using (Microphone Ear = new Microphone())
			{
				Voice.Stop();
				Trouble = Ear.Start();
				Say(Trouble ?? "Listening...");
				while (File.Exists(Button) && Held.Elapsed.TotalSeconds < 90) Thread.Sleep(10);
				Thread.Sleep(250); // the last word often comes after the finger
				if (Trouble == null) Ear.Save(Sound);
			}
			if (Trouble != null) continue;
			if (Held.Elapsed.TotalSeconds < 0.7)
			{
				Say("Hold the button while you talk.");
				continue;
			}
			Say("Writing that down...");
			string Words = Write(Sound);
			if (Words.Length < 3)
			{
				Say("I didn't catch that.");
				continue;
			}
			Change(Claude, Words);
		}
	}

	// One wish, from what was said to a level that the game has taken.
	static void Change(Helper Claude, string Words)
	{
		Note("Player", Words);
		Say("\"" + Words + "\"");
		string Here = ReadText(Path.Combine(Live, "here.md"));
		Match Named = Regex.Match(Here, @"^File: (Levels/[^/\\\r\n]+\.json)", RegexOptions.Multiline);
		if (!Named.Success)
		{
			Say("Pause on a level from the Levels folder first.");
			return;
		}
		string Level = Path.Combine(Root, Named.Groups[1].Value.Replace('/', Path.DirectorySeparatorChar)), Kept = Keep(Level);
		string Message = "The player says: " + Words + "\n\n" + Here + "\nThe file as it is now, before this change, is kept as " + Kept + ".";
		string Picture = Path.Combine(Live, "here.png");
		for (int Round = 0; Round < 4; ++Round)
		{
			DateTime Before = Saved(Level);
			string Trouble;
			string Answer = Claude.Ask(Message, Round == 0 ? Picture : null, delegate(string Doing) { Say("\"" + Words + "\"   " + Doing); }, out Trouble);
			if (Trouble != null)
			{
				Note("Trouble", Trouble);
				Say(Trouble);
				return;
			}
			string Wrong = Saved(Level) == Before ? "" : Refused(Level);
			if (Wrong.Length > 0)
			{
				Note("Game", Wrong);
				Say("Almost. Fixing a mistake in the file...");
				Message = "The game can't read the level like that, and still shows the old one:\n" + Wrong + "\nPut it right. Then answer the player as if this had not happened.";
				continue;
			}
			Note("Claude", Answer);
			Say(Answer);
			if (!Quiet) Voice.Speak(Answer);
			return;
		}
		File.Copy(Path.Combine(Root, Kept.Replace('/', Path.DirectorySeparatorChar)), Level, true);
		Say("I couldn't get that to work, so the level is as it was. Say it another way?");
	}

	// What the game says is wrong with a level that was just saved, or nothing. A game that isn't there says nothing either.
	static string Refused(string Level)
	{
		string Result = Path.Combine(Live, "result.txt");
		DateTime Changed = Saved(Level);
		for (int Wait = 0; Wait < 60; ++Wait)
		{
			if (Saved(Result) >= Changed)
			{
				Thread.Sleep(50);
				string Words = ReadText(Result).Trim();
				if (Words.Length > 0) return Words == "ok" ? "" : Words;
			}
			Thread.Sleep(100);
		}
		return "";
	}

	static string Keep(string Level)
	{
		string Name = Path.GetFileNameWithoutExtension(Level) + "-" + DateTime.Now.ToString("yyyyMMdd-HHmmss", CultureInfo.InvariantCulture) + ".json";
		Directory.CreateDirectory(Path.Combine(Live, "before"));
		File.Copy(Level, Path.Combine(Live, "before", Name), true);
		return "Saved/Live/before/" + Name;
	}

	// Speech to words. Names that belong to the game are given to it first, or a kicker becomes a ticker.
	static string Write(string Sound)
	{
		string Program = Path.Combine(Tools, "whisper-cli.exe"), Voices = Path.Combine(Tools, "ggml-small.en.bin");
		ProcessStartInfo Start = new ProcessStartInfo(Program, "-m \"" + Voices + "\" -f \"" + Sound + "\" -nt -np -t " + Math.Max(2, Environment.ProcessorCount / 2)
			+ " --prompt \"Snowboard level design: kicker, tabletop, rollers, moguls, powder, pillows, landing, lip, bank, berm, gap, rail, box, side trail, steeper, wider, narrower.\"");
		Start.UseShellExecute = false;
		Start.CreateNoWindow = true;
		Start.RedirectStandardOutput = true;
		Start.StandardOutputEncoding = Encoding.UTF8;
		using (Process Runs = Process.Start(Start))
		{
			string Words = Runs.StandardOutput.ReadToEnd();
			Runs.WaitForExit();
			Words = Regex.Replace(Words, @"\[[^\]]*\]|\([^)]*\)", " "); // [BLANK_AUDIO], (wind blowing)
			return Regex.Replace(Words, @"\s+", " ").Trim();
		}
	}

	static void Say(string Words)
	{
		lock (Pen)
		{
			Shown = Words;
			WriteShown();
		}
	}
	static void KeepSaying()
	{
		while (true)
		{
			Thread.Sleep(2000);
			lock (Pen) WriteShown();
		}
	}
	static void WriteShown()
	{
		TryTo(delegate { File.WriteAllText(Path.Combine(Live, "say.txt"), Shown, new UTF8Encoding(false)); });
	}

	// All that was said, for whoever goes on with the level later.
	static void Note(string Who, string Words)
	{
		Console.WriteLine(Who + ": " + Words);
		TryTo(delegate { File.AppendAllText(Path.Combine(Live, "log.txt"), DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss ", CultureInfo.InvariantCulture) + Who + ": " + Words + Environment.NewLine); });
	}

	delegate void Work();
	static void TryTo(Work Do) // the game may have a file open at that moment
	{
		for (int Again = 0; Again < 5; ++Again)
		{
			try { Do(); return; }
			catch (IOException) { Thread.Sleep(15); }
			catch (UnauthorizedAccessException) { Thread.Sleep(15); }
		}
	}
	static DateTime Saved(string File_) { return File.GetLastWriteTimeUtc(File_); }
	static string ReadText(string File_)
	{
		string Text = "";
		if (File.Exists(File_)) TryTo(delegate { Text = File.ReadAllText(File_, Encoding.UTF8); });
		return Text;
	}
}

// One Claude Code that is kept open, so that it knows what was said before and answers without starting up each time.
class Helper : IDisposable
{
	public delegate void Hears(string Doing);
	readonly Process Runs;
	readonly StreamWriter To;
	readonly JavaScriptSerializer Json = new JavaScriptSerializer();
	readonly StringBuilder Complaints = new StringBuilder();

	public Helper(string Root, string Model, string Effort)
	{
		Json.MaxJsonLength = 64 * 1024 * 1024;
		string Program = Environment.GetEnvironmentVariable("HEELSIDE_CLAUDE") ?? "claude.exe";
		ProcessStartInfo Start = new ProcessStartInfo(Program, "-p --input-format stream-json --output-format stream-json --verbose --model " + Model + " --effort " + Effort
			+ " --tools Read,Edit,Write --permission-mode dontAsk --allowedTools \"Read,Edit(/Levels/*.json),Write(/Levels/*.json)\" --strict-mcp-config --disable-slash-commands"
			+ " --append-system-prompt-file \"" + Path.Combine(Root, "Launch", "talk.md") + "\"");
		Start.WorkingDirectory = Root;
		Start.UseShellExecute = false;
		Start.CreateNoWindow = true;
		Start.RedirectStandardInput = Start.RedirectStandardOutput = Start.RedirectStandardError = true;
		Start.StandardOutputEncoding = Encoding.UTF8;
		Runs = Process.Start(Start);
		Runs.ErrorDataReceived += delegate(object From, DataReceivedEventArgs Line) { if (Line.Data != null) lock (Complaints) Complaints.AppendLine(Line.Data); };
		Runs.BeginErrorReadLine();
		To = new StreamWriter(Runs.StandardInput.BaseStream, new UTF8Encoding(false));
	}

	public string Ask(string Words, string Picture, Hears Tell, out string Trouble)
	{
		Trouble = null;
		ArrayList Content = new ArrayList();
		string Seen = Picture == null ? null : Small(Picture);
		if (Seen != null)
		{
			Dictionary<string, object> Source = new Dictionary<string, object>();
			Source["type"] = "base64"; Source["media_type"] = "image/jpeg"; Source["data"] = Seen;
			Dictionary<string, object> Image_ = new Dictionary<string, object>();
			Image_["type"] = "image"; Image_["source"] = Source;
			Content.Add(Image_);
		}
		Dictionary<string, object> Text = new Dictionary<string, object>();
		Text["type"] = "text"; Text["text"] = Words;
		Content.Add(Text);
		Dictionary<string, object> Message = new Dictionary<string, object>(), Line = new Dictionary<string, object>();
		Message["role"] = "user"; Message["content"] = Content;
		Line["type"] = "user"; Line["message"] = Message;
		try
		{
			To.Write(Json.Serialize(Line) + "\n");
			To.Flush();
		}
		catch (IOException) { Trouble = Gone(); return ""; }
		string Got;
		while ((Got = Runs.StandardOutput.ReadLine()) != null)
		{
			if (Got.Length == 0 || Got[0] != '{') continue;
			Dictionary<string, object> Said = Json.Deserialize<Dictionary<string, object>>(Got);
			string Kind = Word(Said, "type");
			if (Kind == "assistant" && Tell != null && Got.Contains("\"tool_use\"")) Tell(Got.Contains("\"Edit\"") || Got.Contains("\"Write\"") ? "Changing the hill..." : "Looking at the level...");
			if (Kind != "result") continue;
			string Answer = Word(Said, "result").Trim();
			object Bad;
			if (Said.TryGetValue("is_error", out Bad) && Bad is bool && (bool)Bad) { Trouble = Answer.Length > 0 ? "Claude: " + Answer : "Claude couldn't answer."; return ""; }
			return Answer;
		}
		Trouble = Gone();
		return "";
	}

	string Gone()
	{
		Runs.WaitForExit(2000);
		lock (Complaints) return "Claude stopped. " + Complaints.ToString().Trim();
	}
	static string Word(Dictionary<string, object> From, string Name) { object Value; return From.TryGetValue(Name, out Value) && Value is string ? (string)Value : ""; }

	// The game's picture, no larger than is of use.
	static string Small(string Picture)
	{
		for (int Again = 0; Again < 10; ++Again)
		{
			try
			{
				using (MemoryStream From = new MemoryStream(File.ReadAllBytes(Picture)))
				using (Image Whole = Image.FromStream(From))
				using (MemoryStream Into = new MemoryStream())
				{
					double By = Math.Min(1.0, 1280.0 / Whole.Width);
					using (Bitmap Less = new Bitmap((int)(Whole.Width * By), (int)(Whole.Height * By), PixelFormat.Format24bppRgb))
					{
						using (Graphics Draws = Graphics.FromImage(Less))
						{
							Draws.InterpolationMode = InterpolationMode.HighQualityBicubic;
							Draws.DrawImage(Whole, 0, 0, Less.Width, Less.Height);
						}
						Less.Save(Into, ImageFormat.Jpeg);
					}
					return Convert.ToBase64String(Into.ToArray());
				}
			}
			catch (Exception) { Thread.Sleep(100); } // it is still being written
		}
		return null;
	}

	public void Dispose()
	{
		try { To.Close(); if (!Runs.WaitForExit(3000)) Runs.Kill(); }
		catch (Exception) { }
	}
}

#if NOWINDOWS
static class Voice
{
	public static void Speak(string Words) { }
	public static void Stop() { }
	public static void Save(string Words, string Sound) { }
}
#else
static class Voice
{
	static readonly System.Speech.Synthesis.SpeechSynthesizer Mouth = new System.Speech.Synthesis.SpeechSynthesizer();
	public static void Speak(string Words) { try { Mouth.SetOutputToDefaultAudioDevice(); Mouth.SpeakAsync(Words); } catch (Exception) { } }
	public static void Stop() { try { Mouth.SpeakAsyncCancelAll(); } catch (Exception) { } }
	public static void Save(string Words, string Sound)
	{
		Mouth.SetOutputToWaveFile(Sound, new System.Speech.AudioFormat.SpeechAudioFormatInfo(16000, System.Speech.AudioFormat.AudioBitsPerSample.Sixteen, System.Speech.AudioFormat.AudioChannel.Mono));
		Mouth.Speak(Words);
		Mouth.SetOutputToNull();
	}
}
#endif

// The microphone that Windows uses by default, 16000 times a second, as whisper wants it.
class Microphone : IDisposable
{
	[StructLayout(LayoutKind.Sequential, Pack = 1)]
	struct Format { public short Tag, Channels; public int Rate, BytesPerSecond; public short Block, Bits, Extra; }
	[StructLayout(LayoutKind.Sequential)]
	struct Header { public IntPtr Data; public int Length, Recorded; public IntPtr User; public int Flags, Loops; public IntPtr Next, Reserved; }
	[DllImport("winmm.dll")] static extern int waveInOpen(out IntPtr In, int Device, ref Format As, IntPtr Call, IntPtr Instance, int Flags);
	[DllImport("winmm.dll")] static extern int waveInPrepareHeader(IntPtr In, IntPtr Head, int Size);
	[DllImport("winmm.dll")] static extern int waveInUnprepareHeader(IntPtr In, IntPtr Head, int Size);
	[DllImport("winmm.dll")] static extern int waveInAddBuffer(IntPtr In, IntPtr Head, int Size);
	[DllImport("winmm.dll")] static extern int waveInStart(IntPtr In);
	[DllImport("winmm.dll")] static extern int waveInReset(IntPtr In);
	[DllImport("winmm.dll")] static extern int waveInClose(IntPtr In);

	const int Rate = 16000, Longest = 95 * Rate * 2; // bytes
	IntPtr In = IntPtr.Zero, Head = IntPtr.Zero, Data = IntPtr.Zero;
	static readonly int Size = Marshal.SizeOf(typeof(Header));

	/// What is wrong, or null.
	public string Start()
	{
		Format As = new Format();
		As.Tag = 1; As.Channels = 1; As.Rate = Rate; As.BytesPerSecond = Rate * 2; As.Block = 2; As.Bits = 16;
		if (waveInOpen(out In, -1, ref As, IntPtr.Zero, IntPtr.Zero, 0) != 0)
		{
			In = IntPtr.Zero;
			return "No microphone. Windows may be keeping desktop apps from it: Settings, Privacy, Microphone.";
		}
		Data = Marshal.AllocHGlobal(Longest);
		Header Whole = new Header();
		Whole.Data = Data; Whole.Length = Longest;
		Head = Marshal.AllocHGlobal(Size);
		Marshal.StructureToPtr(Whole, Head, false);
		return waveInPrepareHeader(In, Head, Size) == 0 && waveInAddBuffer(In, Head, Size) == 0 && waveInStart(In) == 0 ? null : "The microphone won't start.";
	}

	public void Save(string Sound)
	{
		waveInReset(In); // hands back what there is
		int Length = ((Header)Marshal.PtrToStructure(Head, typeof(Header))).Recorded;
		byte[] Bytes = new byte[Length];
		Marshal.Copy(Data, Bytes, 0, Length);
		using (BinaryWriter Out = new BinaryWriter(File.Create(Sound)))
		{
			Out.Write(Encoding.ASCII.GetBytes("RIFF")); Out.Write(36 + Length); Out.Write(Encoding.ASCII.GetBytes("WAVEfmt "));
			Out.Write(16); Out.Write((short)1); Out.Write((short)1); Out.Write(Rate); Out.Write(Rate * 2); Out.Write((short)2); Out.Write((short)16);
			Out.Write(Encoding.ASCII.GetBytes("data")); Out.Write(Length); Out.Write(Bytes);
		}
	}

	public void Dispose()
	{
		if (In != IntPtr.Zero)
		{
			waveInReset(In);
			if (Head != IntPtr.Zero) waveInUnprepareHeader(In, Head, Size);
			waveInClose(In);
		}
		if (Head != IntPtr.Zero) Marshal.FreeHGlobal(Head);
		if (Data != IntPtr.Zero) Marshal.FreeHGlobal(Data);
	}
}
