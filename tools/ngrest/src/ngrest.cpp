// ngrest.mdl: copies remaining personal files, game saves and Java saves off C:.
// Read-only on C:. Copies at most KMaxNew files per boot and resumes later.
#include <apmrec.h>
#include <apmstd.h>
#include <e32base.h>
#include <e32std.h>
#include <f32file.h>
#include <gdi.h>
#include <w32std.h>

const TInt KUidRest = 0x0E4E5058;
const TInt KStartDelay = 3 * 1000000;
const TInt KShowLoops = 40;
const TInt KShowInterval = 250000;
const TInt KMaxLines = 10;
const TInt KLineLen = 28;
const TInt KMaxNew = 20;
const TInt KMaxDepth = 10;

_LIT(KRoot, "E:\\rest\\");
_LIT(KLog, "E:\\rest\\copy.txt");
_LIT(KDone, "E:\\rest\\done.txt");
_LIT(KFailed, "E:\\rest\\failed.txt");

_LIT(KBackground, "C:\\system\\Data\\backgroundimage.mbm");
_LIT(KWelcome, "C:\\system\\Data\\welcomeimage.mbm");
_LIT(KCbs2, "C:\\system\\Data\\cbs\\cbs2.dat");
_LIT(KPushedDb, "C:\\system\\Data\\PushedDecks.db");
_LIT(KSysSnd, "C:\\system\\Data\\syssnd.dat");
_LIT(KMedia, "C:\\system\\Data\\MediaServer.ini");
_LIT(KRealPlayer, "C:\\system\\Data\\RealPlayer.ini");
_LIT(KCommon, "C:\\system\\bootdata\\CommonData.D00");
_LIT(KSystemIni, "C:\\system\\System.ini");
_LIT(KMtm, "C:\\system\\Mtm\\Mtm Registry v2");
_LIT(KRmsProtect, "C:\\system\\MIDlets\\RMSProtectionFile");
_LIT(KOffline, "C:\\Nokia\\Offline.dat");
_LIT(KStarter, "C:\\Nokia\\StarterMonLog.txt");

_LIT(KPushedDecks, "C:\\system\\Data\\pusheddecks\\");
_LIT(KApps, "C:\\system\\Apps\\");
_LIT(KMidp, "C:\\system\\midp\\");
_LIT(KSchedules, "C:\\system\\Schedules\\");
_LIT(KFavourites, "C:\\system\\favourites\\");
_LIT(KInstall, "C:\\system\\install\\");
_LIT(KSounds, "C:\\system\\sounds\\");
_LIT(KNokia, "C:\\Nokia\\");

class CRestRecognizer : public CApaDataRecognizerType
{
  public:
    CRestRecognizer() : CApaDataRecognizerType(TUid::Uid(KUidRest), CApaDataRecognizerType::ELow)
    {
        iCountDataTypes = 0;
    }
    TUint PreferredBufSize() { return 0; }
    TDataType SupportedDataTypeL(TInt /*aIndex*/) const { return TDataType(); }

  private:
    void DoRecognizeL(const TDesC & /*aName*/, const TDesC8 & /*aBuffer*/) { iConfidence = ENotRecognized; }
};

class TRestCopy
{
  public:
    TRestCopy() : iLineCount(0), iLogOpen(EFalse), iCopied(0), iSkipped(0), iErrors(0), iDirErrors(0), iBudget(KMaxNew) {}
    void Run();

  private:
    void AddLine(const TDesC &aLine);
    void Log(const TDesC &aLine);
    void LogFmt(TRefByValue<const TDesC> aFmt, ...);
    TFileName DestFor(const TDesC &aSrc);
    TInt DestSize(const TDesC &aPath);
    TBool SamePath(const TDesC &aLeft, const TDesC &aRight);
    TBool IsDirPath(const TDesC &aPath);
    TBool IsFailed(const TDesC &aSrc);
    void RememberFailed(const TDesC &aSrc);
    void SeedFailed();
    void RecoverHang();
    TInt CopyOne(const TDesC &aSrc);
    void CopyTree(const TDesC &aSrc, TInt aDepth);
    void ShowWindowL();
    void Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont);

    RFs iFs;
    RFile iLog;
    TBool iLogOpen;
    TBuf<KLineLen> iLines[KMaxLines];
    TInt iLineCount;
    TInt iCopied;
    TInt iSkipped;
    TInt iErrors;
    TInt iDirErrors;
    TInt iBudget;
    TBuf8<1024> iBuf;
};

void TRestCopy::AddLine(const TDesC &aLine)
{
    if (iLineCount >= KMaxLines) {
        return;
    }
    iLines[iLineCount].Copy(aLine.Left(KLineLen));
    iLineCount++;
}

void TRestCopy::Log(const TDesC &aLine)
{
    if (!iLogOpen) {
        return;
    }
    TBuf8<280> out;
    out.Copy(aLine.Left(278));
    out.Append(_L8("\r\n"));
    iLog.Write(out);
    iLog.Flush();
}

void TRestCopy::LogFmt(TRefByValue<const TDesC> aFmt, ...)
{
    VA_LIST list;
    VA_START(list, aFmt);
    TBuf<260> line;
    line.FormatList(aFmt, list);
    Log(line);
}

TFileName TRestCopy::DestFor(const TDesC &aSrc)
{
    TFileName dst(KRoot);
    if (aSrc.Length() > 3) {
        dst.Append(aSrc.Mid(3));
    }
    return dst;
}

TInt TRestCopy::DestSize(const TDesC &aPath)
{
    TEntry entry;
    if (iFs.Entry(aPath, entry) != KErrNone) {
        return -1;
    }
    return entry.iSize;
}

TBool TRestCopy::SamePath(const TDesC &aLeft, const TDesC &aRight)
{
    return aLeft.CompareF(aRight) == 0;
}

TBool TRestCopy::IsDirPath(const TDesC &aPath)
{
    TInt len = aPath.Length();
    return len > 0 && (aPath[len - 1] == '\\' || aPath[len - 1] == '/');
}

TBool TRestCopy::IsFailed(const TDesC &aSrc)
{
    // Directory listings and hang-on-entry must be retried. Ignore any
    // failed.txt line that names a directory (trailing slash).
    if (IsDirPath(aSrc)) {
        return EFalse;
    }
    RFile file;
    if (file.Open(iFs, KFailed, EFileRead | EFileShareAny) != KErrNone) {
        return EFalse;
    }
    TBuf8<280> line;
    TBuf8<64> chunk;
    TBool found = EFalse;
    TInt err = KErrNone;
    while (!found && err == KErrNone) {
        err = file.Read(chunk);
        if (err != KErrNone || chunk.Length() == 0) {
            break;
        }
        for (TInt i = 0; i < chunk.Length(); i++) {
            TUint8 ch = chunk[i];
            if (ch == '\n' || ch == '\r') {
                if (line.Length() > 0) {
                    TBuf<280> wide;
                    wide.Copy(line);
                    if (!IsDirPath(wide) && SamePath(wide, aSrc)) {
                        found = ETrue;
                        break;
                    }
                    line.Zero();
                }
            } else if (line.Length() < line.MaxLength()) {
                line.Append(ch);
            }
        }
    }
    if (!found && line.Length() > 0) {
        TBuf<280> wide;
        wide.Copy(line);
        found = !IsDirPath(wide) && SamePath(wide, aSrc);
    }
    file.Close();
    return found;
}

void TRestCopy::RememberFailed(const TDesC &aSrc)
{
    if (IsDirPath(aSrc) || IsFailed(aSrc)) {
        return;
    }
    RFile file;
    TInt err = file.Open(iFs, KFailed, EFileWrite | EFileShareAny);
    if (err != KErrNone) {
        err = file.Create(iFs, KFailed, EFileWrite | EFileShareAny);
    }
    if (err != KErrNone) {
        return;
    }
    TInt pos = 0;
    file.Seek(ESeekEnd, pos);
    TBuf8<280> out;
    out.Copy(aSrc.Left(278));
    out.Append(_L8("\r\n"));
    file.Write(out);
    file.Flush();
    file.Close();
    LogFmt(_L("failed %S"), &aSrc);
}

void TRestCopy::SeedFailed()
{
    RememberFailed(KBackground);
    RememberFailed(KRealPlayer);
    RememberFailed(KCommon);
    _LIT(KBadCfg, "C:\\system\\Apps\\GameMgr\\6R72.cfg");
    RememberFailed(KBadCfg);
}

void TRestCopy::RecoverHang()
{
    RFile file;
    if (file.Open(iFs, KLog, EFileRead | EFileShareAny) != KErrNone) {
        return;
    }
    TBuf8<280> line;
    TBuf8<280> lastTry;
    TBuf8<64> chunk;
    TInt err = KErrNone;
    while (err == KErrNone) {
        err = file.Read(chunk);
        if (err != KErrNone || chunk.Length() == 0) {
            break;
        }
        for (TInt i = 0; i < chunk.Length(); i++) {
            TUint8 ch = chunk[i];
            if (ch == '\n' || ch == '\r') {
                if (line.Length() >= 4 && line.Left(4) == _L8("try ")) {
                    lastTry.Copy(line.Mid(4));
                } else if (line.Length() > 0) {
                    lastTry.Zero();
                }
                line.Zero();
            } else if (line.Length() < line.MaxLength()) {
                line.Append(ch);
            }
        }
    }
    if (line.Length() >= 4 && line.Left(4) == _L8("try ")) {
        lastTry.Copy(line.Mid(4));
    }
    file.Close();
    if (lastTry.Length() > 0) {
        TBuf<280> wide;
        wide.Copy(lastTry);
        // A hang while entering a directory is not a permanent folder failure.
        if (!IsDirPath(wide)) {
            RememberFailed(wide);
        }
    }
}

TInt TRestCopy::CopyOne(const TDesC &aSrc)
{
    if (IsFailed(aSrc)) {
        iSkipped++;
        LogFmt(_L("skip %S"), &aSrc);
        return KErrNone;
    }
    TFileName dst = DestFor(aSrc);
    // System.ini changes size every boot, so one good copy is enough.
    if (SamePath(aSrc, KSystemIni) && DestSize(dst) >= 0) {
        iSkipped++;
        return KErrNone;
    }
    TEntry src;
    TInt err = iFs.Entry(aSrc, src);
    if (err != KErrNone) {
        iErrors++;
        LogFmt(_L("src %d %S"), err, &aSrc);
        RememberFailed(aSrc);
        return err;
    }
    if (DestSize(dst) == src.iSize) {
        iSkipped++;
        return KErrNone;
    }
    if (iBudget <= 0) {
        return KErrNone;
    }
    LogFmt(_L("try %S"), &aSrc);
    TParsePtrC parse(dst);
    iFs.MkDirAll(parse.DriveAndPath());
    RFile in, out;
    err = in.Open(iFs, aSrc, EFileRead | EFileShareAny);
    if (err != KErrNone) {
        iErrors++;
        LogFmt(_L("open %d %S"), err, &aSrc);
        RememberFailed(aSrc);
        return err;
    }
    err = out.Replace(iFs, dst, EFileWrite);
    if (err != KErrNone) {
        in.Close();
        iErrors++;
        LogFmt(_L("create %d %S"), err, &dst);
        return err;
    }
    TInt total = 0;
    while (err == KErrNone) {
        err = in.Read(iBuf);
        if (err != KErrNone || iBuf.Length() == 0) {
            break;
        }
        err = out.Write(iBuf);
        if (err != KErrNone) {
            break;
        }
        total += iBuf.Length();
    }
    in.Close();
    if (err == KErrNone) {
        err = out.Flush();
    }
    out.Close();
    if (err == KErrNone && total != src.iSize) {
        err = KErrCorrupt;
    }
    if (err != KErrNone) {
        iFs.Delete(dst);
        iErrors++;
        LogFmt(_L("copy %d %S"), err, &aSrc);
        RememberFailed(aSrc);
        return err;
    }
    iCopied++;
    iBudget--;
    LogFmt(_L("ok %d %S"), total, &aSrc);
    return KErrNone;
}

void TRestCopy::CopyTree(const TDesC &aSrc, TInt aDepth)
{
    if (aDepth > KMaxDepth) {
        iDirErrors++;
        LogFmt(_L("depth %S"), &aSrc);
        return;
    }
    if (iBudget <= 0) {
        return;
    }
    LogFmt(_L("try %S"), &aSrc);
    CDir *list = NULL;
    TFileName wild(aSrc);
    wild.Append(_L("*"));
    TInt err = iFs.GetDir(wild, KEntryAttNormal | KEntryAttDir | KEntryAttHidden | KEntryAttSystem,
                          ESortNone, list);
    if (err != KErrNone) {
        iErrors++;
        iDirErrors++;
        LogFmt(_L("dir %d %S"), err, &aSrc);
        return;
    }
    for (TInt i = 0; i < list->Count() && iBudget > 0; i++) {
        const TEntry &e = (*list)[i];
        TFileName path(aSrc);
        path.Append(e.iName);
        if (e.IsDir()) {
            path.Append(_L("\\"));
            CopyTree(path, aDepth + 1);
        } else {
            CopyOne(path);
        }
    }
    delete list;
}

void TRestCopy::Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont)
{
    aGc.SetBrushStyle(CGraphicsContext::ESolidBrush);
    aGc.SetBrushColor(KRgbBlack);
    aGc.SetPenColor(KRgbWhite);
    aGc.Clear();
    if (aFont) {
        aGc.UseFont(aFont);
    }
    TInt y = 16;
    for (TInt i = 0; i < iLineCount; i++) {
        aGc.DrawText(iLines[i], TPoint(4, y));
        y += 16;
        if (y > aSize.iHeight - 4) {
            break;
        }
    }
    aGc.DiscardFont();
}

void TRestCopy::ShowWindowL()
{
    RWsSession ws;
    User::LeaveIfError(ws.Connect());
    CleanupClosePushL(ws);

    CWsScreenDevice *screen = new (ELeave) CWsScreenDevice(ws);
    CleanupStack::PushL(screen);
    User::LeaveIfError(screen->Construct());

    RWindowGroup group(ws);
    User::LeaveIfError(group.Construct(KUidRest, ETrue));
    CleanupClosePushL(group);
    group.SetOrdinalPosition(0, 1000);
    group.AutoForeground(ETrue);

    RWindow window(ws);
    User::LeaveIfError(window.Construct(group, KUidRest + 1));
    CleanupClosePushL(window);
    TSize size = screen->SizeInPixels();
    window.SetExtent(TPoint(0, 0), size);
    window.SetBackgroundColor(KRgbBlack);
    window.Activate();

    CWindowGc *gc = new (ELeave) CWindowGc(screen);
    CleanupStack::PushL(gc);
    User::LeaveIfError(gc->Construct());

    CFont *font = NULL;
    TFontSpec spec;
    spec.iHeight = 12;
    screen->GetNearestFontInPixels(font, spec);

    for (TInt i = 0; i < KShowLoops; i++) {
        window.BeginRedraw();
        gc->Activate(window);
        Paint(*gc, size, font);
        gc->Deactivate();
        window.EndRedraw();
        ws.Flush();
        User::After(KShowInterval);
    }

    if (font) {
        screen->ReleaseFont(font);
    }
    CleanupStack::PopAndDestroy(5);
}

void TRestCopy::Run()
{
    User::After(KStartDelay);
    AddLine(_L("REST copy"));
    if (iFs.Connect() != KErrNone) {
        AddLine(_L("fs fail"));
        TRAPD(ignore, ShowWindowL());
        return;
    }
    iFs.MkDirAll(KRoot);
    RecoverHang();
    if (iLog.Open(iFs, KLog, EFileWrite | EFileShareAny) != KErrNone &&
        iLog.Create(iFs, KLog, EFileWrite | EFileShareAny) != KErrNone) {
        iLogOpen = EFalse;
    } else {
        TInt pos = 0;
        iLog.Seek(ESeekEnd, pos);
        iLogOpen = ETrue;
        Log(_L("rest copy start"));
    }

    SeedFailed();
    CopyOne(KWelcome);
    CopyOne(KCbs2);
    CopyOne(KPushedDb);
    CopyOne(KSysSnd);
    CopyOne(KMedia);
    CopyOne(KRealPlayer);
    CopyOne(KCommon);
    CopyOne(KSystemIni);
    CopyOne(KMtm);
    CopyOne(KRmsProtect);
    CopyOne(KOffline);
    CopyOne(KStarter);
    CopyTree(KPushedDecks, 0);
    CopyTree(KApps, 0);
    CopyTree(KMidp, 0);
    CopyTree(KSchedules, 0);
    CopyTree(KFavourites, 0);
    CopyTree(KInstall, 0);
    CopyTree(KSounds, 0);
    CopyTree(KNokia, 0);

    TBuf<KLineLen> line;
    line.Format(_L("copied %d"), iCopied);
    AddLine(line);
    line.Format(_L("skipped %d"), iSkipped);
    AddLine(line);
    line.Format(_L("errors %d"), iErrors);
    AddLine(line);
    line.Format(_L("left %d"), iBudget);
    AddLine(line);
    LogFmt(_L("copied %d skipped %d errors %d left %d"), iCopied, iSkipped, iErrors, iBudget);

    if (iBudget > 0 && iErrors == 0 && iDirErrors == 0 && iCopied == 0) {
        RFile done;
        if (done.Replace(iFs, KDone, EFileWrite) == KErrNone) {
            _LIT8(KOk, "rest complete\r\n");
            done.Write(KOk);
            done.Close();
        }
        AddLine(_L("REST done"));
        Log(_L("rest complete"));
    } else if (iBudget <= 0) {
        AddLine(_L("REST more"));
        Log(_L("rest more"));
    } else {
        AddLine(_L("REST partial"));
        Log(_L("rest partial"));
    }

    if (iLogOpen) {
        iLog.Close();
    }
    iFs.Close();
    TRAPD(err, ShowWindowL());
    (void)err;
}

static TInt RestThread(TAny * /*aPtr*/)
{
    CTrapCleanup *cleanup = CTrapCleanup::New();
    TRestCopy *job = new TRestCopy;
    if (job) {
        job->Run();
        delete job;
    }
    delete cleanup;
    return KErrNone;
}

EXPORT_C CApaDataRecognizerType *CreateRecognizer()
{
    RThread thread;
    if (thread.Create(_L("NGRest"), RestThread, 0x8000, 0x10000, 0x40000, NULL) == KErrNone) {
        thread.Resume();
        thread.Close();
    }
    return new CRestRecognizer;
}

GLDEF_C TInt E32Dll(TDllReason /*aReason*/)
{
    return KErrNone;
}
