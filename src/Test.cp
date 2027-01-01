MODULE RoboTest;
(* Self-test: pure logic first, then real robocopy runs inside %TEMP%\RoboCopyOberonTest. *)

	IMPORT StdLog, RoboWin, RoboJobs;

	VAR bad, good: INTEGER;

	PROCEDURE Check (ok: BOOLEAN; what: ARRAY OF CHAR);
	BEGIN
		IF ok THEN INC(good) ELSE INC(bad); StdLog.String("ERROR test: " + what); StdLog.Ln END
	END Check;

	PROCEDURE Same (IN is, want: ARRAY OF CHAR; what: ARRAY OF CHAR);
	BEGIN
		Check(is = want, what); IF is # want THEN StdLog.String("  got: "); StdLog.String(is); StdLog.Ln END
	END Same;

	PROCEDURE Logic;
		VAR o: RoboJobs.Options; s, t: RoboWin.Line;
	BEGIN
		RoboJobs.SetDefaults(o); RoboJobs.BuildArgs(o, s); Same(s, "/E /MT:8 /R:3 /W:5 /NP", "default options");
		o.mode := RoboJobs.mirror; o.move := RoboJobs.moveAll; o.restartable := TRUE; o.threads := 0; o.retries := -1; o.wait := -1;
		o.noProgress := FALSE; o.monitor := TRUE; o.monChanges := 0; o.monMinutes := 0;
		o.excludeDirs := "tmp| my dir ||"; o.excludeFiles := "*.bak"; o.extra := " /FFT ";
		RoboJobs.BuildArgs(o, s); Same(s, '/MIR /MOVE /Z /MOT:1 /XD "tmp" /XD "my dir" /XF "*.bak" /FFT', "all options");
		RoboJobs.Quote("C:\", s); Same(s, '"C:\."', "quote root");
		RoboJobs.Quote(" D:\a b\ ", s); Same(s, '"D:\a b"', "quote trailing backslash");
		RoboJobs.EscapeBatch("100% a", s); Same(s, "100%% a", "escape percent");
		t := "   Files :     1,234       17      1217         0         2         5";
		Check(RoboJobs.SummaryColumn(t, "Files :", 1) = 1234, "summary total");
		Check(RoboJobs.SummaryColumn(t, "Files :", 2) = 17, "summary copied");
		Check(RoboJobs.SummaryColumn(t, "Files :", 5) = 2, "summary failed");
		Check(RoboJobs.SummaryColumn(t, "Files :", 7) = -1, "summary missing column");
		Check(RoboJobs.SummaryColumn("   Files : *.*", "Files :", 2) = -1, "summary header line");
		Check((RoboJobs.CodeToStatus(0) = RoboJobs.success) & (RoboJobs.CodeToStatus(1) = RoboJobs.success)
			& (RoboJobs.CodeToStatus(3) = RoboJobs.notes) & (RoboJobs.CodeToStatus(9) = RoboJobs.withErrors)
			& (RoboJobs.CodeToStatus(16) = RoboJobs.failed) & (RoboJobs.CodeToStatus(-1) = RoboJobs.cancelled)
			& (RoboJobs.CodeToStatus(-1073741510) = RoboJobs.failed), "status from exit code");
		RoboJobs.Explain(3, s); Same(s, "Files were copied; the destination has extra files or folders.", "explain 3")
	END Logic;

	PROCEDURE Wait (j: RoboJobs.Job; ms: INTEGER);
	BEGIN
		REPEAT RoboWin.Sleep(100); DEC(ms, 100); RoboJobs.Query(j) UNTIL (j.status # RoboJobs.running) OR (ms <= 0)
	END Wait;

	PROCEDURE Runs;
		VAR base, src, dst, p: RoboWin.Path; j, k: RoboJobs.Job; res, i: INTEGER; ok, found: BOOLEAN; c, f: LONGINT; ru: ARRAY 8 OF CHAR;
	BEGIN
		RoboWin.GetEnv("TEMP", base); base := base + "\RoboCopyOberonTest";
		ru[0] := 41FX; ru[1] := 435X; ru[2] := 441X; ru[3] := 43DX; ru[4] := 438X; ru[5] := 0X;	(* Cyrillic "Pesni" *)
		src := base + "\src " + ru + " 100%"; dst := base + "\dst " + ru;
		RoboJobs.SetRoot(base + "\jobs");
		WHILE RoboJobs.count > 0 DO RoboJobs.Stop(RoboJobs.jobs[0]); RoboJobs.Remove(RoboJobs.jobs[0], ok); ASSERT(ok, 100) END;
		RoboWin.MakeDirs(src);
		p := src + "\one.txt"; RoboWin.WriteUtf8(p, "one", ok); Check(ok, "write test file");
		p := src + "\" + ru + ".txt"; RoboWin.WriteUtf8(p, "two", ok);
		p := dst + "\one.txt"; RoboWin.Delete(p); p := dst + "\" + ru + ".txt"; RoboWin.Delete(p);

		j := RoboJobs.New(); j.name := ru + " job"; j.source := src$; j.dest := dst$; RoboJobs.Store(j, ok); Check(ok, "store job");
		RoboJobs.Start(j, res); Check(res = RoboJobs.ok, "start"); Check(j.status = RoboJobs.running, "status running");
		Wait(j, 15000);
		Check(j.exitCode = 1, "exit code 1 (files copied)"); Check(j.status = RoboJobs.success, "status success");
		p := dst + "\" + ru + ".txt"; Check(RoboWin.Exists(p), "Cyrillic file copied");
		RoboJobs.Summary(j, c, f, found); Check(found & (c = 2) & (f = 0), "summary: 2 copied, 0 failed");

		RoboJobs.Refresh; Check(RoboJobs.count = 1, "one job after reload"); k := RoboJobs.jobs[0];
		Check((k.name = j.name) & (k.source = j.source) & (k.dest = j.dest) & (k.opt.threads = 8), "job survives reload");
		Check((k.status = RoboJobs.success) & (k.finished # ""), "result survives reload");

		RoboJobs.Start(k, res); Wait(k, 15000); Check((res = RoboJobs.ok) & (k.exitCode = 0), "second run: nothing to copy");

		k.opt.monitor := TRUE; RoboJobs.Start(k, res); RoboWin.Sleep(1500); RoboJobs.Query(k);
		Check((res = RoboJobs.ok) & (k.status = RoboJobs.running), "watch job keeps running");
		RoboJobs.Start(k, i); Check(i = RoboJobs.alreadyRunning, "no double start");
		RoboJobs.Remove(k, ok); Check(~ok, "running job cannot be removed");
		RoboJobs.Refresh; k := RoboJobs.jobs[0]; Check(k.status = RoboJobs.running, "reconnect to running job");
		RoboJobs.Stop(k); Check(k.status = RoboJobs.cancelled, "stop");

		k.opt.monitor := FALSE; k.source := base + "\does not exist"; RoboJobs.Start(k, res); Wait(k, 15000);
		Check(k.status = RoboJobs.failed, "missing source fails");
		k.dest := k.source + "\"; RoboJobs.Start(k, res); Check(res = RoboJobs.samePath, "same path refused");
		k.dest := ""; RoboJobs.Start(k, res); Check(res = RoboJobs.missingPath, "empty path refused");
		RoboJobs.Remove(k, ok); Check(ok & (RoboJobs.count = 0) & ~RoboWin.Exists(k.dir), "remove job");
		p := dst + "\one.txt"; Check(RoboWin.Exists(p), "removing a job keeps copied files")
	END Runs;

	PROCEDURE Run*;
	BEGIN
		bad := 0; good := 0; Logic; Runs;
		StdLog.String("TESTS passed "); StdLog.Int(good); StdLog.String(" failed "); StdLog.Int(bad); StdLog.Ln
	END Run;

END RoboTest.
