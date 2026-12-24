// nguser.mdl: copies contacts, calendar, notes, mail and photos off C:.
// Read-only on C:. Copies at most KMaxNew files per boot and resumes later.
#include <apmrec.h>
#include <apmstd.h>
#include <e32base.h>
#include <e32std.h>
#include <f32file.h>
#include <gdi.h>
#include <w32std.h>

const TInt KUidUser = 0x0E4E5057;
const TInt KStartDelay = 3 * 1000000;
const TInt KShowLoops = 40;
const TInt KShowInterval = 250000;
const TInt KMaxLines = 10;
const TInt KLineLen = 28;
const TInt KMaxNew = 20;
const TInt KMaxDepth = 10;

_LIT(KRoot, "E:\\userdata\\");
_LIT(KLog, "E:\\userdata\\copy.txt");
_LIT(KDone, "E:\\userdata\\done.txt");

_LIT(KContacts, "C:\\system\\Data\\Contacts.cdb");
_LIT(KCntModel, "C:\\system\\Data\\CntModel.ini");
_LIT(KCalendar, "C:\\system\\Data\\Calendar");
_LIT(KNotepad, "C:\\system\\Data\\Notepad.dat");
_LIT(KBookmarks, "C:\\system\\Data\\Bookmarks.db");
_LIT(KPinboard, "C:\\system\\Data\\Pinboard");
_LIT(KMail, "C:\\system\\Mail\\");
_LIT(KImages, "C:\\Nokia\\Images\\");

class CUserRecognizer : public CApaDataRecognizerType
{
  public:
    CUserRecognizer() : CApaDataRecognizerType(TUid::Uid(KUidUser), CApaDataRecognizerType::ELow)
    {
        iCountDataTypes = 0;
    }
    TUint PreferredBufSize() { return 0; }
    TDataType SupportedDataTypeL(TInt /*aIndex*/) const { return TDataType(); }

  private:
    void DoRecognizeL(const TDesC & /*aName*/, const TDesC8 & /*aBuffer*/) { iConfidence = ENotRecognized; }
};

class TUserCopy
{
  public:
    TUserCopy() : iLineCount(0), iLogOpen(EFalse), iCopied(0), iSkipped(0), iErrors(0), iBudget(KMaxNew) {}
    void Run();

  private:
    void AddLine(const TDesC &aLine);
    void Log(const TDesC &aLine);
    void LogFmt(TRefByValue<const TDesC> aFmt, ...);
    TFileName DestFor(const TDesC &aSrc);
    TInt DestSize(const TDesC &aPath);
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
    TInt iBudget;
    TBuf8<1024> iBuf;
};

void TUserCopy::AddLine(const TDesC &aLine)
{
    if (iLineCount >= KMaxLines) {
        return;
    }
    iLines[iLineCount].Copy(aLine.Left(KLineLen));
    iLineCount++;
}

void TUserCopy::Log(const TDesC &aLine)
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

void TUserCopy::LogFmt(TRefByValue<const TDesC> aFmt, ...)
{
    VA_LIST list;
    VA_START(list, aFmt);
    TBuf<260> line;
    line.FormatList(aFmt, list);
    Log(line);
}

TFileName TUserCopy::DestFor(const TDesC &aSrc)
{
    TFileName dst(KRoot);
    if (aSrc.Length() > 3) {
        dst.Append(aSrc.Mid(3));
    }
    return dst;
}

TInt TUserCopy::DestSize(const TDesC &aPath)
{
    TEntry entry;
    if (iFs.Entry(aPath, entry) != KErrNone) {
        return -1;
    }
    return entry.iSize;
}

TInt TUserCopy::CopyOne(const TDesC &aSrc)
{
    TEntry src;
    TInt err = iFs.Entry(aSrc, src);
    if (err != KErrNone) {
        iErrors++;
        LogFmt(_L("src %d %S"), err, &aSrc);
        return err;
    }
    TFileName dst = DestFor(aSrc);
    if (DestSize(dst) == src.iSize) {
        iSkipped++;
        return KErrNone;
    }
    if (iBudget <= 0) {
        return KErrNone;
    }
    TParsePtrC parse(dst);
    iFs.MkDirAll(parse.DriveAndPath());
    RFile in, out;
    err = in.Open(iFs, aSrc, EFileRead | EFileShareAny);
    if (err != KErrNone) {
        iErrors++;
        LogFmt(_L("open %d %S"), err, &aSrc);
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
        return err;
    }
    iCopied++;
    iBudget--;
    LogFmt(_L("ok %d %S"), total, &aSrc);
    return KErrNone;
}

void TUserCopy::CopyTree(const TDesC &aSrc, TInt aDepth)
{
    if (aDepth > KMaxDepth || iBudget <= 0) {
        return;
    }
    CDir *list = NULL;
    TFileName wild(aSrc);
    wild.Append(_L("*"));
    TInt err = iFs.GetDir(wild, KEntryAttNormal | KEntryAttDir | KEntryAttHidden | KEntryAttSystem,
                          ESortNone, list);
    if (err != KErrNone) {
        iErrors++;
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

void TUserCopy::Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont)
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

void TUserCopy::ShowWindowL()
{
    RWsSession ws;
    User::LeaveIfError(ws.Connect());
    CleanupClosePushL(ws);

    CWsScreenDevice *screen = new (ELeave) CWsScreenDevice(ws);
    CleanupStack::PushL(screen);
    User::LeaveIfError(screen->Construct());

    RWindowGroup group(ws);
    User::LeaveIfError(group.Construct(KUidUser, ETrue));
    CleanupClosePushL(group);
    group.SetOrdinalPosition(0, 1000);
    group.AutoForeground(ETrue);

    RWindow window(ws);
    User::LeaveIfError(window.Construct(group, KUidUser + 1));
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

void TUserCopy::Run()
{
    User::After(KStartDelay);
    AddLine(_L("USER copy"));
    if (iFs.Connect() != KErrNone) {
        AddLine(_L("fs fail"));
        TRAPD(ignore, ShowWindowL());
        return;
    }
    iFs.MkDirAll(KRoot);
    if (iLog.Open(iFs, KLog, EFileWrite | EFileShareAny) != KErrNone &&
        iLog.Create(iFs, KLog, EFileWrite | EFileShareAny) != KErrNone) {
        iLogOpen = EFalse;
    } else {
        TInt pos = 0;
        iLog.Seek(ESeekEnd, pos);
        iLogOpen = ETrue;
        Log(_L("user copy start"));
    }

    CopyOne(KContacts);
    CopyOne(KCntModel);
    CopyOne(KCalendar);
    CopyOne(KNotepad);
    CopyOne(KBookmarks);
    CopyOne(KPinboard);
    CopyTree(KMail, 0);
    CopyTree(KImages, 0);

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

    // Budget remaining means this boot finished the current pass without
    // hitting the per-boot cap. Another boot with skipped==all confirms done.
    if (iBudget > 0 && iErrors == 0 && iCopied == 0) {
        RFile done;
        if (done.Replace(iFs, KDone, EFileWrite) == KErrNone) {
            _LIT8(KOk, "userdata complete\r\n");
            done.Write(KOk);
            done.Close();
        }
        AddLine(_L("USER done"));
        Log(_L("user complete"));
    } else if (iBudget <= 0) {
        AddLine(_L("USER more"));
        Log(_L("user more"));
    } else {
        AddLine(_L("USER partial"));
        Log(_L("user partial"));
    }

    if (iLogOpen) {
        iLog.Close();
    }
    iFs.Close();
    TRAPD(err, ShowWindowL());
    (void)err;
}

static TInt UserThread(TAny * /*aPtr*/)
{
    CTrapCleanup *cleanup = CTrapCleanup::New();
    TUserCopy *job = new TUserCopy;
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
    if (thread.Create(_L("NGUser"), UserThread, 0x8000, 0x10000, 0x40000, NULL) == KErrNone) {
        thread.Resume();
        thread.Close();
    }
    return new CUserRecognizer;
}

GLDEF_C TInt E32Dll(TDllReason /*aReason*/)
{
    return KErrNone;
}
