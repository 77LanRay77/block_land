// 方嶼 — macOS 視窗：唯一使用 Objective-C++ 的檔案
#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>

#include <unistd.h>

#include <optional>
#include <stdexcept>
#include <unordered_map>

#include "platform/Files.h"
#include "platform/Window.h"

namespace {

fy::Key translateKey(unsigned short code) {
  using fy::Key;
  static const std::unordered_map<unsigned short, Key> table = {
      {0x00, Key::A}, {0x0B, Key::B}, {0x08, Key::C}, {0x02, Key::D}, {0x0E, Key::E}, {0x03, Key::F}, {0x05, Key::G}, {0x04, Key::H}, {0x22, Key::I},
      {0x26, Key::J}, {0x28, Key::K}, {0x25, Key::L}, {0x2E, Key::M}, {0x2D, Key::N}, {0x1F, Key::O}, {0x23, Key::P}, {0x0C, Key::Q}, {0x0F, Key::R},
      {0x01, Key::S}, {0x11, Key::T}, {0x20, Key::U}, {0x09, Key::V}, {0x0D, Key::W}, {0x07, Key::X}, {0x10, Key::Y}, {0x06, Key::Z},
      {0x1D, Key::Num0}, {0x12, Key::Num1}, {0x13, Key::Num2}, {0x14, Key::Num3}, {0x15, Key::Num4}, {0x17, Key::Num5}, {0x16, Key::Num6}, {0x1A, Key::Num7}, {0x1C, Key::Num8}, {0x19, Key::Num9},
      {0x52, Key::Num0}, {0x53, Key::Num1}, {0x54, Key::Num2}, {0x55, Key::Num3}, {0x56, Key::Num4}, {0x57, Key::Num5}, {0x58, Key::Num6}, {0x59, Key::Num7}, {0x5B, Key::Num8}, {0x5C, Key::Num9},
      {0x31, Key::Space}, {0x24, Key::Enter}, {0x4C, Key::Enter}, {0x35, Key::Escape}, {0x30, Key::Tab}, {0x33, Key::Backspace}, {0x75, Key::Delete},
      {0x7B, Key::Left}, {0x7C, Key::Right}, {0x7E, Key::Up}, {0x7D, Key::Down}, {0x73, Key::Home}, {0x77, Key::End},
      {0x7A, Key::F1}, {0x78, Key::F2}, {0x63, Key::F3}, {0x76, Key::F4}, {0x60, Key::F5}, {0x61, Key::F6}, {0x62, Key::F7}, {0x64, Key::F8}, {0x65, Key::F9}, {0x6D, Key::F10}, {0x67, Key::F11}, {0x6F, Key::F12},
      {0x2B, Key::Comma}, {0x2F, Key::Period}, {0x2C, Key::Slash}, {0x29, Key::Semicolon}, {0x27, Key::Quote}, {0x21, Key::LeftBracket}, {0x1E, Key::RightBracket}, {0x2A, Key::Backslash}, {0x1B, Key::Minus}, {0x18, Key::Equal}, {0x32, Key::Grave}};
  const auto it = table.find(code);
  return it == table.end() ? Key::None : it->second;
}

// 左右鍵以外的滑鼠按鈕
std::optional<fy::MouseButton> translateButton(NSInteger number) {
  switch (number) {
    case 2: return fy::MouseButton::Middle;
    case 3: return fy::MouseButton::Side1;
    case 4: return fy::MouseButton::Side2;
    default: return std::nullopt;
  }
}

// 視窗、檢視與代理之間共用的狀態
struct SharedState {
  fy::Input queued;  // 事件先寫進這裡，poll 時交給遊戲
  bool closeRequested = false;
  bool captured = false;
  bool textInput = false;
  bool focused = true;
  double caretX = 0, caretY = 0;
};

}  // namespace

// ───────────────────────── 檢視：接收鍵盤、滑鼠與輸入法 ─────────────────────────

@interface FangyuView : NSView <NSTextInputClient> {
 @public
  SharedState* state;
  fy::Input* input;
  NSMutableAttributedString* marked;
  BOOL rightByControl;
}
@end

@implementation FangyuView

- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent*)event { return YES; }
- (BOOL)isOpaque { return YES; }

- (void)track:(NSEvent*)event {
  const NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
  if (!state->captured) input->moveTo(p.x, self.bounds.size.height - p.y);
  input->moveBy(event.deltaX, event.deltaY);
}
- (void)mouseMoved:(NSEvent*)event { [self track:event]; }
- (void)mouseDragged:(NSEvent*)event { [self track:event]; }
- (void)rightMouseDragged:(NSEvent*)event { [self track:event]; }
- (void)otherMouseDragged:(NSEvent*)event { [self track:event]; }

- (void)mouseDown:(NSEvent*)event {
  [self track:event];
  // 在選單裡，沒有右鍵的滑鼠可以按住 Control 點；遊戲中 Control 是蹲下，不能混在一起
  rightByControl = !state->captured && (event.modifierFlags & NSEventModifierFlagControl);
  input->buttonDown(rightByControl ? fy::MouseButton::Right : fy::MouseButton::Left);
}
- (void)mouseUp:(NSEvent*)event {
  input->buttonUp(rightByControl ? fy::MouseButton::Right : fy::MouseButton::Left);
  rightByControl = NO;
}
- (void)rightMouseDown:(NSEvent*)event {
  [self track:event];
  input->buttonDown(fy::MouseButton::Right);
}
- (void)rightMouseUp:(NSEvent*)event { input->buttonUp(fy::MouseButton::Right); }
- (void)otherMouseDown:(NSEvent*)event {
  if (const auto button = translateButton(event.buttonNumber)) input->buttonDown(*button);
}
- (void)otherMouseUp:(NSEvent*)event {
  if (const auto button = translateButton(event.buttonNumber)) input->buttonUp(*button);
}
- (void)scrollWheel:(NSEvent*)event {
  using enum fy::WheelNotches::Source;
  if (state->captured && event.momentumPhase != NSEventPhaseNone) return;  // 手指離開觸控板後的慣性不要繼續換物品
  const double delta = event.scrollingDeltaY;
  if (!event.hasPreciseScrollingDeltas) {
    // 系統依快慢改過距離，真正的格數在另一個欄位；沒有填的話，一筆就是一格
    const double raw = std::abs(CGEventGetDoubleValueField(event.CGEvent, kCGScrollWheelEventRawDeltaAxis1));
    const double notches = raw > .01 && raw < 12 ? raw : 1;
    if (delta != 0) input->scroll(Wheel, delta > 0 ? notches : -notches, event.timestamp);
    return;
  }
  // 只有手指在觸控板上滑才有手勢的階段；由別的程式代送的，是驅動程式做出來的平滑捲動
  const bool gesture = event.phase != NSEventPhaseNone || event.momentumPhase != NSEventPhaseNone;
  const bool relayed = CGEventGetIntegerValueField(event.CGEvent, kCGEventSourceUnixProcessID) != 0;
  input->scroll(gesture && !relayed ? Touch : Smooth, delta, event.timestamp);
}

- (void)keyDown:(NSEvent*)event {
  const fy::Key key = translateKey(event.keyCode);
  const bool composing = marked.length > 0;
  if (!composing) input->keyDown(key, event.isARepeat);
  if (event.modifierFlags & NSEventModifierFlagCommand) input->keyUp(key);  // 按住 Command 時系統不會送出放開事件
  if (state->textInput) [self interpretKeyEvents:@[ event ]];
}
- (void)keyUp:(NSEvent*)event { input->keyUp(translateKey(event.keyCode)); }
- (void)flagsChanged:(NSEvent*)event {
  const NSEventModifierFlags flags = event.modifierFlags;
  auto sync = [&](NSEventModifierFlags mask, fy::Key key) {
    if (flags & mask) {
      if (!input->held(key)) input->keyDown(key);
    } else {
      input->keyUp(key);
    }
  };
  sync(NSEventModifierFlagShift, fy::Key::Shift);
  sync(NSEventModifierFlagControl, fy::Key::Control);
  sync(NSEventModifierFlagOption, fy::Key::Option);
  sync(NSEventModifierFlagCommand, fy::Key::Command);
}

// ── NSTextInputClient：讓注音、拼音等輸入法可以組字 ──
- (void)insertText:(id)string replacementRange:(NSRange)range {
  NSString* text = [string isKindOfClass:[NSAttributedString class]] ? [string string] : string;
  if (text.length && [text characterAtIndex:0] >= 0x20) input->type(text.UTF8String);
  [self unmarkText];
}
- (void)setMarkedText:(id)string selectedRange:(NSRange)selected replacementRange:(NSRange)range {
  marked = [string isKindOfClass:[NSAttributedString class]] ? [[NSMutableAttributedString alloc] initWithAttributedString:string] : [[NSMutableAttributedString alloc] initWithString:string];
  input->setComposition(marked.string.UTF8String);
}
- (void)unmarkText {
  marked = [[NSMutableAttributedString alloc] init];
  input->setComposition("");
}
- (BOOL)hasMarkedText { return marked.length > 0; }
- (NSRange)markedRange { return marked.length ? NSMakeRange(0, marked.length) : NSMakeRange(NSNotFound, 0); }
- (NSRange)selectedRange { return NSMakeRange(0, 0); }
- (NSArray<NSAttributedStringKey>*)validAttributesForMarkedText { return @[]; }
- (NSAttributedString*)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actual { return nil; }
- (NSUInteger)characterIndexForPoint:(NSPoint)point { return 0; }
- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actual {
  const NSRect local = NSMakeRect(state->caretX, self.bounds.size.height - state->caretY, 1, 1);
  return [self.window convertRectToScreen:[self convertRect:local toView:nil]];
}
- (void)doCommandBySelector:(SEL)selector {
}

@end

// ───────────────────────── 代理：視窗與程式的生命週期 ─────────────────────────

@interface FangyuDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate> {
 @public
  SharedState* state;
  fy::Input* input;
  std::function<void()> resized;
}
@end

@implementation FangyuDelegate
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)app {
  state->closeRequested = true;  // 讓遊戲先存檔再離開
  return NSTerminateCancel;
}
- (BOOL)windowShouldClose:(NSWindow*)window {
  state->closeRequested = true;
  return NO;
}
- (void)windowDidResize:(NSNotification*)note {
  if (resized) resized();
}
- (void)windowDidResignKey:(NSNotification*)note {
  state->focused = false;
  input->releaseAll();
}
- (void)windowDidBecomeKey:(NSNotification*)note { state->focused = true; }
// 切換全螢幕的動畫期間會漏掉按鍵放開的事件
- (void)windowDidEnterFullScreen:(NSNotification*)note { input->releaseAll(); }
- (void)windowDidExitFullScreen:(NSNotification*)note { input->releaseAll(); }
- (BOOL)applicationSupportsSecureRestorableState:(NSApplication*)app { return YES; }
@end

namespace fy {

namespace {

class MacWindow : public Window {
 public:
  MacWindow(const std::string& title, Size points) {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    delegate_ = [[FangyuDelegate alloc] init];
    delegate_->state = &state_;
    delegate_->input = &state_.queued;
    [NSApp setDelegate:delegate_];
    buildMenu(@(title.c_str()));

    const NSRect screen = NSScreen.mainScreen.visibleFrame;
    const NSRect frame = NSMakeRect(0, 0, std::min<double>(points.width, screen.size.width * .94), std::min<double>(points.height, screen.size.height * .92));
    window_ = [[NSWindow alloc] initWithContentRect:frame styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable backing:NSBackingStoreBuffered defer:NO];
    window_.title = @(title.c_str());
    window_.delegate = delegate_;
    window_.minSize = NSMakeSize(720, 480);
    window_.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
    window_.acceptsMouseMovedEvents = YES;
    window_.releasedWhenClosed = NO;
    window_.colorSpace = NSColorSpace.sRGBColorSpace;
    window_.backgroundColor = [NSColor colorWithSRGBRed:.06 green:.16 blue:.17 alpha:1];

    view_ = [[FangyuView alloc] initWithFrame:frame];
    view_->state = &state_;
    view_->input = &state_.queued;
    view_->marked = [[NSMutableAttributedString alloc] init];
    view_.wantsBestResolutionOpenGLSurface = YES;
    const NSOpenGLPixelFormatAttribute attributes[] = {NSOpenGLPFAOpenGLProfile, NSOpenGLProfileVersion4_1Core, NSOpenGLPFAAccelerated, NSOpenGLPFADoubleBuffer, NSOpenGLPFAColorSize, 24, 0};
    NSOpenGLPixelFormat* format = [[NSOpenGLPixelFormat alloc] initWithAttributes:attributes];
    if (!format) throw std::runtime_error("這台 Mac 不支援 OpenGL 4.1");
    context_ = [[NSOpenGLContext alloc] initWithFormat:format shareContext:nil];
    window_.contentView = view_;
    [context_ setView:view_];
    [context_ makeCurrentContext];
    const GLint interval = 1;
    [context_ setValues:&interval forParameter:NSOpenGLContextParameterSwapInterval];

    delegate_->resized = [this] {
      [context_ update];
      if (onLiveResize && view_.inLiveResize) onLiveResize();
    };
    [window_ center];
    [window_ makeKeyAndOrderFront:nil];
    [window_ makeFirstResponder:view_];
    [NSApp finishLaunching];
    [NSApp activateIgnoringOtherApps:YES];
  }

  ~MacWindow() override {
    captureMouse(false);
    window_.delegate = nil;
    [NSApp setDelegate:nil];
    [NSOpenGLContext clearCurrentContext];
    [window_ close];
  }

  bool poll(Input& input) override {
    @autoreleasepool {
      state_.queued.beginFrame();
      while (NSEvent* event = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:nil inMode:NSDefaultRunLoopMode dequeue:YES]) [NSApp sendEvent:event];
      [NSApp updateWindows];
      input = state_.queued;
    }
    const bool close = state_.closeRequested;
    state_.closeRequested = false;
    return !close;
  }

  void present() override {
    @autoreleasepool {
      [context_ flushBuffer];
      // 視窗被完全遮住時垂直同步不會等待；沒在玩的時候也不必畫滿每一幀，放慢一點省電
      if (!(window_.occlusionState & NSWindowOcclusionStateVisible)) usleep(50'000);
      else if (!state_.focused) usleep(25'000);
    }
  }

  Size pixels() const override {
    const NSRect r = [view_ convertRectToBacking:view_.bounds];
    return {static_cast<int>(r.size.width), static_cast<int>(r.size.height)};
  }
  double pixelRatio() const override { return window_.backingScaleFactor; }
  bool focused() const override { return state_.focused; }

  void captureMouse(bool on) override {
    if (on == state_.captured) return;
    state_.captured = on;
    const NSRect f = [window_ convertRectToScreen:[view_ convertRect:view_.bounds toView:nil]];
    const CGPoint center = CGPointMake(NSMidX(f), NSScreen.screens.firstObject.frame.size.height - NSMidY(f));
    CGWarpMouseCursorPosition(center);  // 確保點擊落在視窗內
    CGAssociateMouseAndMouseCursorPosition(!on);
    if (on) [NSCursor hide];
    else [NSCursor unhide];
    state_.queued.moveTo(view_.bounds.size.width / 2, view_.bounds.size.height / 2);
  }

  void setFullscreen(bool on) override {
    if (on != isFullscreen()) [window_ toggleFullScreen:nil];
  }
  bool isFullscreen() const override { return (window_.styleMask & NSWindowStyleMaskFullScreen) != 0; }

  void setTextInput(bool active, double x, double y) override {
    if (state_.textInput && !active) {
      [view_ unmarkText];
      [view_.inputContext discardMarkedText];
    }
    state_.textInput = active;
    state_.caretX = x;
    state_.caretY = y;
  }

  std::string clipboard() const override {
    NSString* text = [NSPasteboard.generalPasteboard stringForType:NSPasteboardTypeString];
    return text ? text.UTF8String : "";
  }

 private:
  static void buildMenu(NSString* name) {
    NSMenu* bar = [[NSMenu alloc] init];
    NSMenuItem* appItem = [bar addItemWithTitle:@"" action:nil keyEquivalent:@""];
    NSMenu* app = [[NSMenu alloc] init];
    [app addItemWithTitle:[@"關於" stringByAppendingString:name] action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
    [app addItem:[NSMenuItem separatorItem]];
    [app addItemWithTitle:[@"隱藏" stringByAppendingString:name] action:@selector(hide:) keyEquivalent:@"h"];
    [app addItemWithTitle:[@"結束" stringByAppendingString:name] action:@selector(terminate:) keyEquivalent:@"q"];
    appItem.submenu = app;
    NSMenuItem* windowItem = [bar addItemWithTitle:@"" action:nil keyEquivalent:@""];
    NSMenu* window = [[NSMenu alloc] initWithTitle:@"視窗"];
    [window addItemWithTitle:@"縮到最小" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
    NSMenuItem* full = [window addItemWithTitle:@"切換全螢幕" action:@selector(toggleFullScreen:) keyEquivalent:@"f"];
    full.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagControl;
    windowItem.submenu = window;
    [NSApp setMainMenu:bar];
  }

  SharedState state_;
  FangyuDelegate* delegate_ = nil;
  NSWindow* window_ = nil;
  FangyuView* view_ = nil;
  NSOpenGLContext* context_ = nil;
};

}  // namespace

std::unique_ptr<Window> Window::openNative(const std::string& title, Size points) { return std::make_unique<MacWindow>(title, points); }

void Window::showError(const std::string& title, const std::string& detail) {
  @autoreleasepool {
    [NSApplication sharedApplication];
    NSAlert* alert = [[NSAlert alloc] init];
    alert.alertStyle = NSAlertStyleCritical;
    alert.messageText = @(title.c_str());
    alert.informativeText = @(detail.c_str());
    [alert runModal];
  }
}

bool moveToTrash(const std::filesystem::path& path) {
  @autoreleasepool {
    return [NSFileManager.defaultManager trashItemAtURL:[NSURL fileURLWithPath:@(path.c_str())] resultingItemURL:nil error:nil];
  }
}

void revealInFinder(const std::filesystem::path& path) {
  @autoreleasepool {
    [NSWorkspace.sharedWorkspace activateFileViewerSelectingURLs:@[ [NSURL fileURLWithPath:@(path.c_str())] ]];
  }
}

}  // namespace fy
