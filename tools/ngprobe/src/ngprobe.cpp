// ngprobe.mdl: proves whether a memory-card recognizer actually runs on a
// white-screen N-Gage, and reports C:/E: status on the LCD.
//
// AppArc loads every recognizer in ?:\system\recogs\ at boot. This one
// recognises nothing. CreateRecognizer() starts a helper thread and returns
// at once so boot is not delayed. The helper waits a few seconds, measures
// the drives, writes E:\probe\probe.txt if the card is writable, then paints
// the results on a high-priority window for about 45 seconds.
#include <aknglobalnote.h>
#include <apmrec.h>
#include <apmstd.h>
#include <bitstd.h>
#include <e32base.h>
#include <e32std.h>
#include <e32svr.h>
#include <f32file.h>
#include <gdi.h>
#include <w32std.h>

const TInt KUidProbe = 0x0E4E5052;
const TInt KStartDelay = 3 * 1000000;
const TInt KShowLoops = 180;
const TInt KShowInterval = 250000;
const TInt KMaxLines = 12;
const TInt KLineLen = 28;

_LIT(KProbeDir, "E:\\probe\\");
_LIT(KProbeFile, "E:\\probe\\probe.txt");
_LIT(KRamProbe, "D:\\probe.txt");
_LIT(KCWrite, "C:\\probe.tmp");

class CProbeRecognizer : public CApaDataRecognizerType
{
  public:
    CProbeRecognizer() : CApaDataRecognizerType(TUid::Uid(KUidProbe), CApaDataRecognizerType::ELow)
    {
        iCountDataTypes = 0;
    }
    TUint PreferredBufSize() { return 0; }
    TDataType SupportedDataTypeL(TInt /*aIndex*/) const { return TDataType(); }

  private:
    void DoRecognizeL(const TDesC & /*aName*/, const TDesC8 & /*aBuffer*/) { iConfidence = ENotRecognized; }
};

class TProbe
{
  public:
    TProbe() : iLineCount(0) {}
    void Run();

  private:
    void Collect();
    void AddLine(const TDesC &aLine);
    void AddDrive(RFs &aFs, TInt aDrive, const TDesC &aLabel);
    TInt TryWrite(RFs &aFs, const TDesC &aPath);
    void WriteLog(RFs &aFs);
    void Show();
    void ShowWindowL();
    void ShowDirectL();
    void ShowNoteL();
    void Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont);

    TBuf<KLineLen> iLines[KMaxLines];
    TInt iLineCount;
};

void TProbe::AddLine(const TDesC &aLine)
{
    if (iLineCount >= KMaxLines) {
        return;
    }
    iLines[iLineCount].Copy(aLine.Left(KLineLen));
    iLineCount++;
}

void TProbe::AddDrive(RFs &aFs, TInt aDrive, const TDesC &aLabel)
{
    TVolumeInfo vi;
    TBuf<KLineLen> line;
    TInt err = aFs.Volume(vi, aDrive);
    if (err != KErrNone) {
        line.Format(_L("%S vol %d"), &aLabel, err);
    } else {
        line.Format(_L("%S free %d"), &aLabel, (TInt)vi.iFree.Low());
    }
    AddLine(line);
}

TInt TProbe::TryWrite(RFs &aFs, const TDesC &aPath)
{
    RFile file;
    TInt err = file.Replace(aFs, aPath, EFileWrite | EFileShareAny);
    if (err != KErrNone) {
        return err;
    }
    _LIT8(KMark, "probe\r\n");
    err = file.Write(KMark);
    if (err == KErrNone) {
        err = file.Flush();
    }
    file.Close();
    return err;
}

void TProbe::Collect()
{
    AddLine(_L("PROBE loaded"));

    RFs fs;
    TInt err = fs.Connect();
    TBuf<KLineLen> line;
    line.Format(_L("fs %d"), err);
    AddLine(line);
    if (err != KErrNone) {
        return;
    }

    AddDrive(fs, EDriveC, _L("C"));
    AddDrive(fs, EDriveD, _L("D"));
    AddDrive(fs, EDriveE, _L("E"));

    fs.MkDirAll(KProbeDir);
    TInt eWrite = TryWrite(fs, KProbeFile);
    line.Format(_L("E write %d"), eWrite);
    AddLine(line);

    TInt dWrite = TryWrite(fs, KRamProbe);
    line.Format(_L("D write %d"), dWrite);
    AddLine(line);

    TInt cWrite = TryWrite(fs, KCWrite);
    line.Format(_L("C write %d"), cWrite);
    AddLine(line);
    if (cWrite == KErrNone) {
        fs.Delete(KCWrite);
    }

    WriteLog(fs);
    fs.Close();
}

void TProbe::WriteLog(RFs &aFs)
{
    RFile file;
    if (file.Replace(aFs, KProbeFile, EFileWrite | EFileShareAny) != KErrNone) {
        return;
    }
    for (TInt i = 0; i < iLineCount; i++) {
        TBuf8<KLineLen + 2> out;
        out.Copy(iLines[i]);
        out.Append(_L8("\r\n"));
        file.Write(out);
    }
    file.Flush();
    file.Close();
}

void TProbe::Paint(CBitmapContext &aGc, const TSize &aSize, const CFont *aFont)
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

void TProbe::ShowWindowL()
{
    RWsSession ws;
    User::LeaveIfError(ws.Connect());
    CleanupClosePushL(ws);

    CWsScreenDevice *screen = new (ELeave) CWsScreenDevice(ws);
    CleanupStack::PushL(screen);
    User::LeaveIfError(screen->Construct());

    RWindowGroup group(ws);
    User::LeaveIfError(group.Construct(KUidProbe, ETrue));
    CleanupClosePushL(group);
    group.SetOrdinalPosition(0, 1000);
    group.AutoForeground(ETrue);

    RWindow window(ws);
    User::LeaveIfError(window.Construct(group, KUidProbe + 1));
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
    CleanupStack::PopAndDestroy(5); // gc, window, group, screen, ws
}

void TProbe::ShowDirectL()
{
    User::LeaveIfError(RFbsSession::Connect());
    CFbsScreenDevice *screen = NULL;
    TRAPD(err, screen = CFbsScreenDevice::NewL(_L("scdv"), EColor4K));
    if (err != KErrNone) {
        TRAP(err, screen = CFbsScreenDevice::NewL(_L("scdv"), EColor64K));
    }
    User::LeaveIfError(err);
    CleanupStack::PushL(screen);
    screen->SetAutoUpdate(ETrue);

    CFbsBitGc *gc = NULL;
    User::LeaveIfError(screen->CreateContext(gc));
    CleanupStack::PushL(gc);
    gc->Activate(screen);

    CFont *font = NULL;
    TFontSpec spec;
    spec.iHeight = 12;
    screen->GetNearestFontInPixels(font, spec);
    TSize size = screen->SizeInPixels();

    for (TInt i = 0; i < KShowLoops; i++) {
        Paint(*gc, size, font);
        screen->Update();
        User::After(KShowInterval);
    }

    if (font) {
        screen->ReleaseFont(font);
    }
    CleanupStack::PopAndDestroy(2); // gc, screen
    RFbsSession::Disconnect();
}

void TProbe::ShowNoteL()
{
    TBuf<80> text;
    for (TInt i = 0; i < iLineCount; i++) {
        if (text.Length() + iLines[i].Length() + 1 > text.MaxLength()) {
            break;
        }
        if (i > 0) {
            text.Append(' ');
        }
        text.Append(iLines[i]);
    }
    CAknGlobalNote *note = CAknGlobalNote::NewLC();
    note->ShowNoteL(EAknGlobalInformationNote, text);
    CleanupStack::PopAndDestroy(note);
}

void TProbe::Show()
{
    TBuf<40> toast;
    toast.Copy(_L("PROBE"));
    if (iLineCount > 2) {
        toast.Append(' ');
        toast.Append(iLines[2]);
    }
    User::InfoPrint(toast);

    TRAPD(err, ShowWindowL());
    if (err != KErrNone) {
        TRAP(err, ShowDirectL());
    }
    TRAP(err, ShowNoteL());
}

void TProbe::Run()
{
    User::InfoPrint(_L("PROBE start"));
    User::After(KStartDelay);
    Collect();
    Show();
}

static TInt ProbeThread(TAny * /*aPtr*/)
{
    CTrapCleanup *cleanup = CTrapCleanup::New();
    TProbe *probe = new TProbe;
    if (probe) {
        probe->Run();
        delete probe;
    }
    delete cleanup;
    return KErrNone;
}

EXPORT_C CApaDataRecognizerType *CreateRecognizer()
{
    RThread thread;
    if (thread.Create(_L("NGProbe"), ProbeThread, 0x4000, 0x10000, 0x40000, NULL) == KErrNone) {
        thread.SetPriority(EPriorityNormal);
        thread.Resume();
        thread.Close();
    } else {
        User::InfoPrint(_L("PROBE thread fail"));
    }
    return new CProbeRecognizer;
}

GLDEF_C TInt E32Dll(TDllReason /*aReason*/)
{
    return KErrNone;
}
