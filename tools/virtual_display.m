// Gives macOS an extra display, "Hubba", for as long as this program runs. tools/monitor.sh
// captures that display and streams it to the panel.
//
// It uses CoreGraphics' private CGVirtualDisplay classes (the same ones virtual-display apps
// use), declared by hand below, so a macOS update can break it.
//
//   clang -fobjc-arc -framework Cocoa tools/virtual_display.m -o virtual_display
//   ./virtual_display [scale] [seconds]
// scale: the desktop is 160*scale x 135*scale pixels and is shrunk onto the 160x135 panel.
// The default is 5 (800 x 675), the smallest that System Settings > Displays will list:
// anything under about 800 x 600 works as a display but is hidden there. Scales 6, 8 and 10
// are offered as further resolutions in Settings. seconds: quit after that long (default:
// run until killed).
#import <Cocoa/Cocoa.h>

@interface CGVirtualDisplayMode : NSObject
- (instancetype)initWithWidth:(NSUInteger)width height:(NSUInteger)height refreshRate:(double)refreshRate;
@end

@interface CGVirtualDisplaySettings : NSObject
@property(nonatomic) unsigned int hiDPI;
@property(nonatomic, strong) NSArray<CGVirtualDisplayMode *> *modes;
@end

@interface CGVirtualDisplayDescriptor : NSObject
@property(nonatomic, strong) dispatch_queue_t queue;
@property(nonatomic, strong) NSString *name;
@property(nonatomic) unsigned int maxPixelsWide, maxPixelsHigh;
@property(nonatomic) CGSize sizeInMillimeters;
@property(nonatomic) unsigned int serialNum, productID, vendorID;
@end

@interface CGVirtualDisplay : NSObject
- (instancetype)initWithDescriptor:(CGVirtualDisplayDescriptor *)descriptor;
- (BOOL)applySettings:(CGVirtualDisplaySettings *)settings;
@property(readonly, nonatomic) CGDirectDisplayID displayID;
@end

int main(int argc, char **argv) {
  @autoreleasepool {
    const int scale = argc > 1 ? atoi(argv[1]) : 5;
    if (scale < 1 || scale > 16) {
      fprintf(stderr, "scale must be 1..16\n");
      return 2;
    }
    if (scale < 5) fprintf(stderr, "note: below scale 5 the display works but System Settings does not list it\n");
    // the chosen size first, then the other sizes Settings will offer
    NSMutableArray<CGVirtualDisplayMode *> *modes = [NSMutableArray array];
    int largest = scale;
    for (NSNumber *n in @[ @(scale), @5, @6, @8, @10 ]) {
      const int k = n.intValue;
      if (k == scale && modes.count) continue;
      [modes addObject:[[CGVirtualDisplayMode alloc] initWithWidth:160 * k height:135 * k refreshRate:60]];
      if (k > largest) largest = k;
    }
    const int w = 160 * largest, h = 135 * largest; // the most pixels any offered size needs

    CGVirtualDisplayDescriptor *descriptor = [CGVirtualDisplayDescriptor new];
    descriptor.queue = dispatch_get_main_queue();
    descriptor.name = @"Hubba";
    descriptor.maxPixelsWide = w;
    descriptor.maxPixelsHigh = h;
    descriptor.sizeInMillimeters = CGSizeMake(200, 168.75); // the panel's real size
    descriptor.vendorID = 0x4855, descriptor.productID = 0x4242;
    descriptor.serialNum = getenv("HUBBA_SERIAL") ? atoi(getenv("HUBBA_SERIAL")) : 1; // a second display needs its own
    CGVirtualDisplay *display = [[CGVirtualDisplay alloc] initWithDescriptor:descriptor];

    CGVirtualDisplaySettings *settings = [CGVirtualDisplaySettings new];
    settings.hiDPI = 0;
    settings.modes = modes;
    if (!display || ![display applySettings:settings]) {
      fprintf(stderr, "macOS refused the virtual display. Is one already running? Only one \"Hubba\" can exist.\n");
      return 1;
    }

    // Once macOS has it, print the name ffmpeg's avfoundation input knows this screen by:
    // "Capture screen N", where N is its position in the active display list.
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
      const CGDirectDisplayID id = display.displayID;
      CGDirectDisplayID active[32];
      uint32_t count = 0;
      CGGetActiveDisplayList(32, active, &count);
      for (uint32_t i = 0; i < count; i++)
        if (active[i] == id) {
          printf("Capture screen %u\n", i);
          fflush(stdout);
        }
      fprintf(stderr, "virtual display %u: %zu x %zu, %s\n", id, CGDisplayPixelsWide(id), CGDisplayPixelsHigh(id),
              CGDisplayIsActive(id) ? "active" : "NOT active");
    });
    if (argc > 2)
      dispatch_after(dispatch_time(DISPATCH_TIME_NOW, atoi(argv[2]) * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
        exit(0);
      });
    [[NSRunLoop mainRunLoop] run];
  }
}
