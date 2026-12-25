// Heelside.exe: plays the opening film at once, starts the game behind it with Ride.bat, and steps aside when the
// film is over or skipped and the game has drawn. Unreal needs from 10 to 60 seconds before it can show anything
// itself. A film skipped before that gives way to the title and a line that fills. So does a start that goes
// straight to a level, and a game without a film.
//
// Ride.bat compiles this with the C# compiler that comes with Windows, which knows C# only up to version 5.
// Anything written after the name goes to the game.
//
// The game (LaunchPicture.cpp) learns two names from here:
//   HEELSIDE_PICTURE  an event that it sets once it has drawn
//   HEELSIDE_FILM     an event that exists until this program steps aside after a film. The game holds its title
//                     back that long, and sets the event if the player skips the film in its window.
using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows.Forms;
using System.Windows.Forms.Integration;
using Media = System.Windows.Controls.MediaElement;

[assembly: AssemblyTitle("Heelside")]
[assembly: AssemblyProduct("Heelside")]

class Picture : Form
{
	static readonly Color Paper = Color.FromArgb(231, 220, 200), Ink = Color.FromArgb(24, 21, 19), Red = Color.FromArgb(196, 54, 28);
	const double UsualSeconds = 20.0; // until a first start has been timed

	readonly string Home = AppDomain.CurrentDomain.BaseDirectory;
	readonly string Arguments;
	readonly EventWaitHandle Drawn;
	readonly string DrawnName = "Heelside-" + Guid.NewGuid().ToString("N");
	readonly Stopwatch Clock = Stopwatch.StartNew();
	readonly System.Windows.Forms.Timer Beat = new System.Windows.Forms.Timer();
	readonly bool Building;
	double Expected = UsualSeconds;
	Process Starter;
	Bitmap Backdrop;
	PointF[] Track;
	string Trouble;
	bool Ready;

	// The film, while there is one.
	static readonly System.Windows.Media.Color FilmPaper = System.Windows.Media.Color.FromRgb(216, 204, 184); // its own, as in RideHUD.cpp
	const double LastPaper = 1.4; // s of empty paper at its end, as in GameUi.h
	bool FilmComes; // until it has been started
	ElementHost Stage;
	System.Windows.Controls.Border Sheet; // paper over the film, which is black until some moments after its clock starts
	Media Film;
	EventWaitHandle FilmRuns;
	double Leaving = -1.0; // s since the film began to fade, or -1
	uint Pressed = 0xffffffff; // buttons of all gamepads at the last look

	[STAThread]
	static void Main(string[] args)
	{
		SetProcessDPIAware();
		SetCurrentProcessExplicitAppUserModelID("Heelside.Game"); // one taskbar button with the game's, as in HeelsideWindow.cpp
		Application.EnableVisualStyles();
		// As typed, quotes included.
		string line = Environment.CommandLine;
		Match name = Regex.Match(line, "^\\s*(\"[^\"]*\"|\\S+)\\s*");
		Application.Run(new Picture(line.Substring(name.Length)));
	}

	Picture(string arguments)
	{
		Arguments = arguments;
		Drawn = new EventWaitHandle(false, EventResetMode.ManualReset, DrawnName);
		Building = !File.Exists(Path.Combine(Home, "Binaries\\Win64\\UnrealEditor-SnowboardCarve.dll"));
		double seconds;
		if (File.Exists(TimeFile) && double.TryParse(File.ReadAllText(TimeFile), NumberStyles.Float, CultureInfo.InvariantCulture, out seconds))
		{
			Expected = Math.Max(3.0, Math.Min(120.0, seconds));
		}

		Text = "Heelside";
		string icon = Path.Combine(Home, "Build\\Windows\\Application.ico");
		Icon = File.Exists(icon) ? new Icon(icon) : Icon.ExtractAssociatedIcon(Application.ExecutablePath);
		BackColor = Paper;
		DoubleBuffered = true;
		AutoScaleMode = AutoScaleMode.None;
		StartPosition = FormStartPosition.Manual;
		// Where the game's own window will be, so that the picture seems to turn into the game.
		if (Regex.IsMatch(arguments, "-fullscreen", RegexOptions.IgnoreCase))
		{
			FormBorderStyle = FormBorderStyle.None;
			Bounds = Screen.PrimaryScreen.Bounds;
		}
		else
		{
			MaximizeBox = false;
			Rectangle room = Screen.PrimaryScreen.WorkingArea;
			ClientSize = new Size(Math.Min(Number("resx", 1600), room.Width), Math.Min(Number("resy", 900), room.Height));
			MinimumSize = MaximumSize = Size; // the frame of a window that can be resized, like the game's, but it can't
			// Unreal puts the inside of its window in the middle, not the frame.
			Point inside = PointToScreen(Point.Empty);
			Location = new Point(Number("winx", room.X + (room.Width - ClientSize.Width) / 2 - (inside.X - Left)),
				Number("winy", Math.Max(room.Y, room.Y + (room.Height - ClientSize.Height) / 2 - (inside.Y - Top))));
		}
		Prepare();
		if (WantsFilm())
		{
			FilmComes = true;
			FilmRuns = new EventWaitHandle(false, EventResetMode.ManualReset, DrawnName + "-film");
		}
		Beat.Interval = 33;
		Beat.Tick += delegate { Watch(); };
	}

	string TimeFile { get { return Path.Combine(Home, "Saved\\LoadingSeconds.txt"); } }

	int Number(string name, int otherwise)
	{
		Match found = Regex.Match(Arguments, "-" + name + "=(-?\\d{1,5})", RegexOptions.IgnoreCase);
		return found.Success ? int.Parse(found.Groups[1].Value) : otherwise;
	}

	/** The parts that don't move, painted once. */
	void Prepare()
	{
		int w = ClientSize.Width, h = ClientSize.Height;
		Backdrop = new Bitmap(w, h, PixelFormat.Format32bppPArgb);
		using (Graphics g = Graphics.FromImage(Backdrop))
		{
			g.Clear(Paper);
			g.InterpolationMode = InterpolationMode.HighQualityBicubic;
			string painted = Path.Combine(Home, "BoardSim\\data\\private\\menu\\title.png");
			string plain = Path.Combine(Home, "Content\\Splash\\Splash.png");
			if (File.Exists(painted)) // the title screen's own, which stays out of the public repository
			{
				using (Image title = Image.FromFile(painted))
				{
					float wide = w * 0.52f, high = wide * title.Height / title.Width;
					g.DrawImage(title, (w - wide) / 2, h * 0.42f - high / 2, wide, high);
				}
			}
			else if (File.Exists(plain))
			{
				using (Image splash = Image.FromFile(plain))
				{
					float scale = Math.Max(w / (float)splash.Width, h / (float)splash.Height);
					g.DrawImage(splash, (w - splash.Width * scale) / 2, (h - splash.Height * scale) / 2, splash.Width * scale, splash.Height * scale);
				}
			}
		}
		// Linked turns, which the red line rides along.
		Track = new PointF[161];
		for (int i = 0; i < Track.Length; ++i)
		{
			float along = i / (float)(Track.Length - 1);
			Track[i] = new PointF(w * (0.36f + 0.28f * along), h * (0.80f + 0.014f * (float)Math.Sin(along * Math.PI * 7)));
		}
	}

	string FilmFile { get { return Path.Combine(Home, "Content\\Movies\\Opening.mp4"); } }

	/** Only for someone starting the game to play it, as in RiderPawn.cpp, so not with any word that asks for more than a kind of window. */
	bool WantsFilm()
	{
		string rest = Regex.Replace(Arguments, "-(fullscreen|windowed|(resx|resy|winx|winy|saveddirsuffix)=\\S+)", "", RegexOptions.IgnoreCase);
		return !Building && rest.Trim().Length == 0 && File.Exists(FilmFile);
	}

	void StartFilm()
	{
		Film = new Media();
		Film.LoadedBehavior = Film.UnloadedBehavior = System.Windows.Controls.MediaState.Manual;
		Film.Volume = SavedVolume();
		Film.MediaFailed += delegate { DropFilm(); };
		Film.Source = new Uri(FilmFile);
		System.Windows.Controls.Grid sheet = new System.Windows.Controls.Grid();
		sheet.Background = new System.Windows.Media.SolidColorBrush(FilmPaper);
		sheet.Children.Add(Film);
		Sheet = new System.Windows.Controls.Border();
		Sheet.Background = sheet.Background;
		sheet.Children.Add(Sheet);
		sheet.MouseDown += delegate { SkipFilm(); };
		sheet.KeyDown += delegate { SkipFilm(); };
		Stage = new ElementHost();
		Stage.Dock = DockStyle.Fill;
		Stage.Child = sheet;
		Controls.Add(Stage);
		Film.Play();
	}

	/** Settings, Sound. The game keeps it as a line "volume 0.8". */
	double SavedVolume()
	{
		string file = Path.Combine(Home, "Saved\\Ride.txt");
		double share;
		Match found = File.Exists(file) ? Regex.Match(File.ReadAllText(file), "^volume[ =]([0-9.]+)", RegexOptions.Multiline) : Match.Empty;
		return found.Success && double.TryParse(found.Groups[1].Value, NumberStyles.Float, CultureInfo.InvariantCulture, out share) ? Math.Min(1.0, share) : 1.0;
	}

	/** This computer cannot play it here, so the game may try. */
	void DropFilm()
	{
		if (Film != null)
		{
			CloseStage();
			FilmRuns.Close();
			FilmRuns = null;
		}
	}

	void SkipFilm()
	{
		if (Film != null && Leaving < 0.0 && Clock.Elapsed.TotalSeconds > 0.6)
		{
			Leaving = Clock.Elapsed.TotalSeconds;
		}
	}

	void CloseStage()
	{
		Film.Close();
		Film = null;
		Controls.Remove(Stage);
		Stage.Dispose();
		Stage = null;
		Invalidate();
	}

	void WatchFilm()
	{
		bool pad = PadPressed(), key = KeyPressed(); // both every time, to know what is new
		if (FilmRuns.WaitOne(0) || Trouble != null || pad || (key && GameInFront()))
		{
			SkipFilm();
		}
		if (Film.NaturalDuration.HasTimeSpan && (Film.NaturalDuration.TimeSpan - Film.Position).TotalSeconds < LastPaper)
		{
			SkipFilm();
		}
		if (Leaving < 0.0)
		{
			double shown = Film.Position.TotalSeconds;
			if (shown > 0.0)
			{
				Sheet.Opacity = Math.Max(0.0, Math.Min(1.0, 1.0 - (shown - 0.3) / 0.25));
			}
			else if (Clock.Elapsed.TotalSeconds > 10.0)
			{
				DropFilm(); // it never began
			}
			return;
		}
		double left = 1.0 - (Clock.Elapsed.TotalSeconds - Leaving) / 0.4;
		Sheet.Opacity = Math.Max(Sheet.Opacity, Math.Min(1.0, 1.0 - left));
		Film.Volume = Math.Min(Film.Volume, Math.Max(0.0, left));
		if (left <= 0.0 && !Ready) // else the paper stays until the game's title comes up on it
		{
			CloseStage();
		}
	}

	/** The game's window takes the keyboard when it opens, seconds before the game listens. */
	bool KeyPressed()
	{
		bool fresh = false;
		for (int key = 0x08; key < 0xFF; ++key)
		{
			bool shifts = key == 0x09 || (key >= 0x10 && key <= 0x12) || key == 0x5B || key == 0x5C || (key >= 0xA0 && key <= 0xB7); // Alt+Tab, volume and the like
			if ((GetAsyncKeyState(key) & 1) != 0 && !shifts) // pressed since the last look
			{
				fresh = true;
			}
		}
		return fresh;
	}

	static bool GameInFront()
	{
		StringBuilder kind = new StringBuilder(64), title = new StringBuilder(64);
		IntPtr front = GetForegroundWindow();
		GetClassName(front, kind, kind.Capacity);
		GetWindowText(front, title, title.Capacity);
		return kind.ToString() == "UnrealWindow" && title.ToString().StartsWith("Heelside");
	}

	/** Any new button on any gamepad. The game reads them too, but only once it runs. */
	bool PadPressed()
	{
		uint now = 0;
		for (uint pad = 0; pad < 4; ++pad)
		{
			JoyInfo info = new JoyInfo();
			info.size = (uint)Marshal.SizeOf(typeof(JoyInfo));
			info.flags = 0x80; // JOY_RETURNBUTTONS
			if (joyGetPosEx(pad, ref info) == 0)
			{
				now |= info.buttons;
			}
		}
		bool fresh = (now & ~Pressed) != 0;
		Pressed = now;
		return fresh;
	}

	protected override bool ProcessCmdKey(ref Message message, Keys key)
	{
		SkipFilm();
		return base.ProcessCmdKey(ref message, key);
	}

	protected override void OnShown(EventArgs e)
	{
		base.OnShown(e);
		Refresh(); // on the screen before anything slow
		ProcessStartInfo start = new ProcessStartInfo("cmd.exe", "/d /s /c \"\"" + Path.Combine(Home, "Ride.bat") + "\" " + Arguments + "\"");
		start.WorkingDirectory = Home;
		start.UseShellExecute = false;
		start.CreateNoWindow = true;
		start.EnvironmentVariables["HEELSIDE_PICTURE"] = DrawnName;
		if (FilmRuns != null)
		{
			start.EnvironmentVariables["HEELSIDE_FILM"] = DrawnName + "-film";
		}
		try
		{
			Starter = Process.Start(start);
		}
		catch (Exception problem)
		{
			Trouble = "The game could not be started. " + problem.Message;
		}
		if (FilmRuns != null && Trouble == null)
		{
			StartFilm(); // takes a moment, so the game gets going first
		}
		FilmComes = false;
		Beat.Start();
	}

	void Watch()
	{
		if (!Ready && Drawn.WaitOne(0))
		{
			Ready = true;
			// A start with a save folder of its own leaves the player's alone.
			if (!Building && !Regex.IsMatch(Arguments, "-saveddirsuffix=", RegexOptions.IgnoreCase))
			{
				try
				{
					Directory.CreateDirectory(Path.GetDirectoryName(TimeFile));
					File.WriteAllText(TimeFile, Clock.Elapsed.TotalSeconds.ToString("0.0", CultureInfo.InvariantCulture));
				}
				catch (IOException) { } // only the pace of the line hangs on it
				catch (UnauthorizedAccessException) { }
			}
		}
		if (Film != null)
		{
			WatchFilm();
		}
		if (Ready && (Film == null || (Leaving >= 0.0 && Sheet.Opacity >= 1.0)))
		{
			Beat.Stop();
			if (FilmRuns != null)
			{
				FilmRuns.Close(); // the game's title may come up
			}
			IntPtr game = FindWindow("UnrealWindow", "Heelside");
			if (game != IntPtr.Zero && GetForegroundWindow() == Handle) // not if the player is busy elsewhere
			{
				SetForegroundWindow(game);
			}
			Close();
			return;
		}
		if (Trouble == null && !Ready && Starter.HasExited)
		{
			// The numbers are Ride.bat's.
			Trouble = Starter.ExitCode == 2 ? "Unreal Engine 5.9 was not found on this PC."
				: Starter.ExitCode == 3 ? "The game could not be built. Run Ride.bat -plain to see why."
				: "The game closed before it had started. Saved\\Logs\\SnowboardCarve.log may say why.";
		}
		if (Trouble != null && Film == null)
		{
			Beat.Stop();
			TopMost = false;
			Invalidate();
			return;
		}
		// The game's window opens black some seconds before it draws. Stay over that one, but never over a question
		// from Unreal or over whatever the player has turned to meanwhile.
		bool cover = false;
		IntPtr front = GetForegroundWindow();
		if (front != IntPtr.Zero && front != Handle)
		{
			cover = GameInFront();
		}
		else
		{
			cover = TopMost;
		}
		if (TopMost != cover)
		{
			if (cover && WindowState == FormWindowState.Normal)
			{
				Point there = new Point();
				ClientToScreen(front, ref there);
				Point here = PointToScreen(Point.Empty);
				Location = new Point(Left + there.X - here.X, Top + there.Y - here.Y); // in case Unreal chose another place
			}
			TopMost = cover;
		}
		Invalidate(new Rectangle(0, (int)(ClientSize.Height * 0.74), ClientSize.Width, (int)(ClientSize.Height * 0.24)));
	}

	protected override void OnPaint(PaintEventArgs e)
	{
		Graphics g = e.Graphics;
		int w = ClientSize.Width, h = ClientSize.Height;
		if (FilmComes)
		{
			g.Clear(Color.FromArgb(FilmPaper.R, FilmPaper.G, FilmPaper.B));
			return;
		}
		g.DrawImageUnscaled(Backdrop, 0, 0);
		g.SmoothingMode = SmoothingMode.AntiAlias;
		using (Font font = new Font("Georgia", Math.Max(12f, h * 0.024f), GraphicsUnit.Pixel))
		using (SolidBrush ink = new SolidBrush(Ink))
		using (StringFormat middle = new StringFormat())
		{
			middle.Alignment = StringAlignment.Center;
			string words = Trouble != null ? Trouble : Building ? "Building the game first. This takes a few minutes." : "Loading";
			g.DrawString(words, font, ink, new RectangleF(w * 0.1f, h * 0.87f, w * 0.8f, h * 0.1f), middle);
		}
		if (Trouble != null)
		{
			return;
		}
		// Follows the time the last start took. It slows down rather than stop when this one takes longer.
		double part = Clock.Elapsed.TotalSeconds / (Building ? 240.0 : Expected);
		part = part < 0.8 ? part : 1.0 - 0.2 * Math.Exp(-(part - 0.8) / 0.2);
		int last = Math.Max(1, (int)(part * (Track.Length - 1)));
		using (Pen faint = new Pen(Color.FromArgb(40, Ink), h * 0.004f))
		using (Pen carve = new Pen(Red, h * 0.008f))
		{
			faint.StartCap = faint.EndCap = carve.StartCap = carve.EndCap = LineCap.Round;
			carve.LineJoin = faint.LineJoin = LineJoin.Round;
			g.DrawLines(faint, Track);
			PointF[] ridden = new PointF[last + 1];
			Array.Copy(Track, ridden, last + 1);
			g.DrawLines(carve, ridden);
		}
	}

	protected override void OnPaintBackground(PaintEventArgs e) { } // OnPaint covers it all

	[StructLayout(LayoutKind.Sequential)]
	struct JoyInfo
	{
		public uint size, flags, x, y, z, r, u, v, buttons, buttonNumber, hat, reserved1, reserved2;
	}

	[DllImport("winmm.dll")] static extern uint joyGetPosEx(uint pad, ref JoyInfo info);
	[DllImport("user32.dll")] static extern short GetAsyncKeyState(int key);
	[DllImport("user32.dll")] static extern bool SetProcessDPIAware();
	[DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
	[DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr window, ref Point point);
	[DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr window);
	[DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindWindow(string kind, string title);
	[DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr window, StringBuilder name, int size);
	[DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowText(IntPtr window, StringBuilder text, int size);
	[DllImport("shell32.dll", CharSet = CharSet.Unicode)] static extern int SetCurrentProcessExplicitAppUserModelID(string id);
}
