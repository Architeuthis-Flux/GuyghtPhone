// testolomew: the Testolomew firmware's screen, live, as a 135 x 160 X11 program (README.md).
//
// The whole firmware runs here as it does in Testolomew's tools/hostsim: main.cpp's setup(), then
// jOS.serviceAll() pass after pass. That simulator's own source is included below for its simulated probe
// (`world`), its directives and its panel copy (simPanel); only its script-reading main() is set aside. What
// this file adds is the real clock, the window (xwin.cpp), the keys and the mouse, a probe that moves by
// itself or goes where Hubba's real one is (--probe), and the real sensor board on a serial port in the
// probe's place (--tty).
#define main simScriptMain
#include "sim.cpp" // (found through the Makefile's -I <Testolomew>/tools/hostsim)
#undef main

#include <cmath>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#ifndef NO_X11
#include "xwin.h"
#endif
#ifdef __APPLE__ // (the Mac's name for a file's time to the nanosecond: the headless build is tried there)
#define st_mtim st_mtimespec
#endif

#define FRAME_W 135
#define FRAME_H 160
#define LOOP_SLEEP_US 2000   // between passes: the firmware's fastest service is every 3 ms
#define ORBIT_S 30.0         // the simulated probe: once round the breadboard in this long
#define PROBE_STALE_S 0.3    // --probe: a file older than this says nothing (Hubba rewrites it 50 times a second)
#define PROBE_READ_US 20000  // ...and it is read this often
#define DRAG_START_PX 4      // the mouse: further than this from where it went down is a drag, not a click
#define DRAG_FULL_PX 40.0f   // ...and this far is the joystick hard over

static volatile sig_atomic_t quitNow = 0;
static void onSignal( int ) {
    quitNow = 1;
}

static bool verbose = false;
static void serialSink( uint8_t c ) { // what the firmware prints on its console: dropped, or to stderr with -v
    if ( verbose )
        fputc( c, stderr );
}

static uint64_t wallUs( ) {
    timespec t;
    clock_gettime( CLOCK_MONOTONIC, &t );
    return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
}

// The simulated probe round the breadboard: along rows 4 to 27 and back, across the channel from one half to
// the other, its point on the board for a sixth of the way and lifted up to 6 mm for the next, leaning 20
// degrees. The same arithmetic as sim.cpp's `@magnet row`, at any place and not only in a hole.
static void probeOrbit( double seconds ) {
    const float turn = 2.0f * (float)M_PI * (float)( seconds / ORBIT_S ), lean = 20.0f * (float)M_PI / 180.0f;
    const RowPlace a = rowGridHolePlace( 4, 3 ), b = rowGridHolePlace( 27, 3 );
    Vec3 tip = rowGridToBoard( &rowCounter.grid, 0.5f * ( a.along + b.along ) - 0.5f * ( b.along - a.along ) * cosf( turn ), a.acrossMm * sinf( turn ) );
    tip.z = world.surfaceZ + world.slopeX * tip.x + world.slopeY * tip.y + fmaxf( 0.0f, -6.0f * sinf( 3.0f * turn ) );
    world.shaft = { sinf( lean ), 0.0f, cosf( lean ) };
    const float up = world.tipMm >= 0.0f ? world.tipMm : magLocator.tipOffsetMm; // the magnet sits this far up the shaft
    world.magnet = { tip.x + up * world.shaft.x, tip.y + up * world.shaft.y, tip.z + up * world.shaft.z };
    world.moving = false;
    world.on = true;
}

// The real probe in the simulated one's place (--probe): the file Hubba keeps of its magnet fit, $HUBBA_RUN/magnet,
// one line of twelve numbers, X Y Z OK ERROR PX PY HEIGHT MX MY MZ STRENGTH, rewritten whole. The picture the real
// probe is held over is this program's own, so the whole 135 x 160 of it is laid over the whole breadboard the way
// the firmware's maps draw one (PlayService::tracePlace): row 1 at the left edge and row 30 at the right, the 1-30
// half above the 31-60 one, the outer rails at the top and bottom edges. PX PY is where the probe's point is,
// HEIGHT how far it is above the board, in mm as they come. The surface and the tip's length are the locator's
// own, as they are at that moment, so the firmware reads back HEIGHT whatever the menu's surface says.
// No fit (OK 0), a file older than PROBE_STALE_S, none at all, or one that is not twelve numbers: no probe, as
// sim.cpp's `@magnet off`. X Y Z, ERROR and STRENGTH are not used.
static void probeFromFile( const char* path ) {
    static uint64_t nextUs = 0;
    if ( simMicros < nextUs )
        return;
    nextUs = simMicros + PROBE_READ_US;
    world.on = world.moving = false;
    FILE* f = fopen( path, "r" );
    if ( f == nullptr )
        return;
    struct stat st;
    float v[ 14 ];
    int got = 0; // twelve numbers, and since 2026-12-12 two more: the lean as the picture has it (LX LY)
    while ( got < 14 && fscanf( f, "%f", &v[ got ] ) == 1 && std::isfinite( v[ got ] ) )
        got++;
    const bool whole = fstat( fileno( f ), &st ) == 0 && got >= 12;
    fclose( f );
    timespec now;
    clock_gettime( CLOCK_REALTIME, &now );
    if ( !whole || v[ 3 ] == 0.0f || ( now.tv_sec - st.st_mtim.tv_sec ) + ( now.tv_nsec - st.st_mtim.tv_nsec ) * 1e-9 > PROBE_STALE_S )
        return;
    const float along = 0.5f + ROWGRID_ROWS_PER_HALF * v[ 5 ] / FRAME_W;
    const float across = ( PROBELED_V6_RAIL_OUTER_MM + 0.5f * ROWGRID_PITCH_MM ) * ( 1.0f - 2.0f * v[ 6 ] / FRAME_H );
    Vec3 tip = rowGridToBoard( &rowCounter.grid, along, across );
    tip.z = magLocator.surfaceAt( tip.x, tip.y ) + fmaxf( 0.0f, v[ 7 ] );
    // The lean is the moment's, pointing up whichever pole is up, and turned from the panel's frame to the picture's
    // as Beagle/desk/probe.py turns the place: the picture's right (rows going up) is the panel's +y, its top (the
    // 1-30 half) the panel's -x. Only the drawn shaft and the tilt go by it: the point is at PX PY however it leans.
    // Not tried against a real probe: a shaft that leans the wrong way on the screen is these two signs.
    const float up = v[ 10 ] < 0.0f ? -1.0f : 1.0f, n = sqrtf( v[ 8 ] * v[ 8 ] + v[ 9 ] * v[ 9 ] + v[ 10 ] * v[ 10 ] );
    world.shaft = n > 1e-6f ? Vec3{ up * v[ 9 ] / n, -up * v[ 8 ] / n, up * v[ 10 ] / n } : Vec3{ 0, 0, 1 };
    // With LX LY the lean is Hubba's own turning of it into the picture, by the map that places the pointer: the
    // picture's right is this board's +x, the picture's down its -y. (Kevin, 2026-12-12: "testolomew has the probe
    // flipped left to right": the two signs above are the panel's nominal way round, and his panel needs the
    // pointer mirrored across, probe_flip x, which the place already had through PX and the lean had not.)
    const float m = got >= 14 ? sqrtf( v[ 12 ] * v[ 12 ] + v[ 13 ] * v[ 13 ] + v[ 10 ] * v[ 10 ] ) : 0.0f;
    if ( m > 1e-6f )
        world.shaft = Vec3{ up * v[ 12 ] / m, -up * v[ 13 ] / m, up * v[ 10 ] / m };
    const float length = world.tipMm >= 0.0f ? world.tipMm : magLocator.tipOffsetMm; // the magnet sits this far up the shaft
    world.magnet = { tip.x + length * world.shaft.x, tip.y + length * world.shaft.y, tip.z + length * world.shaft.z };
    world.on = true;
}

// The ATtiny's serial port as the Stream the MMC link drains (MmcLink.h), in place of sim.cpp's LinkStub.
class TtyStream : public Stream {
  public:
    using Print::write;
    int fd = -1;
    unsigned long bytes = 0; // read since it was opened
    bool begin( const char* path ) {
        fd = open( path, O_RDWR | O_NOCTTY | O_NONBLOCK );
        if ( fd < 0 )
            return false;
        termios t;
        if ( tcgetattr( fd, &t ) == 0 ) { // 115200 8N1, raw (MMCBENCH_UART_BAUD)
            cfmakeraw( &t );
            cfsetispeed( &t, B115200 );
            cfsetospeed( &t, B115200 );
            t.c_cflag |= CLOCAL | CREAD;
            tcsetattr( fd, TCSANOW, &t );
        } else {
            fprintf( stderr, "testolomew: %s is not a serial port (read as it is)\n", path );
        }
        return true;
    }
    int available( ) override {
        fill( );
        return count - at;
    }
    int read( ) override {
        fill( );
        return at < count ? buffer[ at++ ] : -1;
    }
    int peek( ) override {
        fill( );
        return at < count ? buffer[ at ] : -1;
    }
    size_t write( uint8_t c ) override { return ::write( fd, &c, 1 ) == 1 ? 1 : 0; }

  private:
    uint8_t buffer[ 512 ];
    int count = 0, at = 0;
    void fill( ) {
        if ( at < count )
            return;
        ssize_t n = ::read( fd, buffer, sizeof( buffer ) );
        count = n > 0 ? (int)n : 0;
        at = 0;
        bytes += count;
    }
};
static TtyStream ttyStream;

#ifndef NO_X11
static int keyControl( int code ) { // xwin.h's key codes as the firmware's controls; -1 = not one
    switch ( code ) {
    case 'U': return IN_NAV_UP;
    case 'D': return IN_NAV_DOWN;
    case 'L': return IN_NAV_LEFT;
    case 'R': return IN_NAV_RIGHT;
    case '\n': return IN_NAV_PRESS;
    case 'a': return IN_BTN_A;
    case 'b': return IN_BTN_B;
    case 'r': return IN_BTN_RED;
    }
    return -1;
}

// A plain left click, for a hand with only a mouse: the middle half of the window is the nav press, outside it
// the nearest edge's direction.
static InputControl clickControl( int x, int y ) {
    const float nx = ( x - FRAME_W * 0.5f ) / ( FRAME_W * 0.5f ), ny = ( y - FRAME_H * 0.5f ) / ( FRAME_H * 0.5f );
    if ( fabsf( nx ) < 0.5f && fabsf( ny ) < 0.5f )
        return IN_NAV_PRESS;
    return fabsf( nx ) > fabsf( ny ) ? ( nx < 0 ? IN_NAV_LEFT : IN_NAV_RIGHT ) : ( ny < 0 ? IN_NAV_UP : IN_NAV_DOWN );
}

// A control down or up. A press shorter than the firmware's own tap (INPUT_TAP_MS; its debounce is 20 ms) is
// held on to that length: xdotool, or a quick finger while the board is busy, delivers the press and the release
// to the same pass of the loop, and the firmware would never see the control down.
static void control( InputControl c, bool down ) {
    static uint64_t downAtUs[ IN_CONTROL_COUNT ];
    if ( down ) {
        downAtUs[ c ] = simMicros;
        input.simPress( c );
    } else if ( simMicros - downAtUs[ c ] < INPUT_TAP_MS * 1000u ) {
        input.simHold( c, INPUT_TAP_MS - (uint32_t)( ( simMicros - downAtUs[ c ] ) / 1000u ) );
    } else {
        input.simRelease( c );
    }
}

static bool dragging = false, dragged = false;
static int dragX = 0, dragY = 0;
static float slider = 0.5f;

static void onEvent( const XwEvent& e ) {
    if ( e.kind == XW_KEY ) {
        const int c = keyControl( e.code );
        if ( e.code == 27 )
            quitNow = 1;
        else if ( c >= 0 )
            control( (InputControl)c, e.down );
    } else if ( e.kind == XW_BUTTON && e.code == 1 ) { // left: a drag is the joystick, a click the nav stick
        if ( e.down ) {
            dragging = true;
            dragged = false;
            dragX = e.x;
            dragY = e.y;
        } else if ( dragging ) {
            dragging = false;
            if ( dragged )
                input.simJoystickOff( );
            else
                input.simTap( clickControl( e.x, e.y ) );
        }
    } else if ( e.kind == XW_BUTTON && ( e.code == 2 || e.code == 3 ) ) { // middle is A, right is B: held as long as the button
        control( e.code == 2 ? IN_BTN_A : IN_BTN_B, e.down );
    } else if ( e.kind == XW_BUTTON && e.down ) { // the wheel is the slider, a twentieth a notch
        slider += e.code == 4 ? 0.05f : e.code == 5 ? -0.05f : 0.0f;
        slider = slider < 0.0f ? 0.0f : slider > 1.0f ? 1.0f : slider;
        input.simSlider( slider );
    } else if ( e.kind == XW_MOTION && dragging ) {
        const int dx = e.x - dragX, dy = e.y - dragY;
        if ( dragged || abs( dx ) > DRAG_START_PX || abs( dy ) > DRAG_START_PX ) {
            dragged = true;
            input.simJoystick( dx / DRAG_FULL_PX, -dy / DRAG_FULL_PX, 0 ); // + is right and up
        }
    }
}
#endif

static bool writePpm( const char* path ) {
    FILE* f = fopen( path, "wb" );
    if ( f == nullptr )
        return false;
    static uint8_t rgb[ FRAME_W * FRAME_H * 3 ];
    rgb888( simPanel, rgb, FRAME_W * FRAME_H );
    fprintf( f, "P6\n%d %d\n255\n", FRAME_W, FRAME_H );
    bool ok = fwrite( rgb, 1, sizeof( rgb ), f ) == sizeof( rgb );
    return fclose( f ) == 0 && ok;
}

static int usage( ) {
    fprintf( stderr, "usage: testolomew [--still] [--probe <file>] [--tty <port>] [--settings <file>] [--type <text>] [--no-grab] [-v]\n"
                     "       testolomew --headless <frames> <out.ppm> [--still] [--probe <file>] [--tty <port>] [--settings <file>] [--type <text>] [-v]\n"
                     "  arrows: nav   Enter: nav press   a b r: the A, B and red buttons   Escape: quit\n"
                     "  mouse: left drag = joystick, left click = nav (middle: press, edges: that way), middle = A, right = B, wheel = slider\n" );
    return 2;
}

int main( int argc, char** argv ) {
    bool still = false, grab = true;
    const char *tty = nullptr, *ppm = nullptr, *probe = nullptr;
    int headless = 0;
    static std::string settingsFile; // (kept: EEPROM.file points into it)
    std::vector<std::string> typed;  // --type: what to type on the firmware's console once it has booted
    for ( int i = 1; i < argc; i++ ) {
        const std::string a = argv[ i ];
        if ( a == "--still" )
            still = true;
        else if ( a == "--no-grab" )
            grab = false;
        else if ( a == "-v" )
            verbose = true;
        else if ( a == "--tty" && i + 1 < argc )
            tty = argv[ ++i ];
        else if ( a == "--probe" && i + 1 < argc )
            probe = argv[ ++i ];
        else if ( a == "--settings" && i + 1 < argc )
            settingsFile = argv[ ++i ];
        else if ( a == "--type" && i + 1 < argc )
            typed.push_back( argv[ ++i ] );
        else if ( a == "--headless" && i + 2 < argc && atoi( argv[ i + 1 ] ) > 0 ) {
            headless = atoi( argv[ ++i ] );
            ppm = argv[ ++i ];
        } else
            return usage( );
    }
    if ( tty != nullptr ) // each is in the simulated probe's place: the sensor board's own wins (the desktop's launcher always gives --probe)
        probe = nullptr;
    // What the menu sets is kept in ~/.testolomew-settings (a headless run keeps nothing unless told where).
    if ( settingsFile.empty( ) && headless == 0 )
        settingsFile = std::string( getenv( "HOME" ) != nullptr ? getenv( "HOME" ) : "." ) + "/.testolomew-settings";
    if ( !settingsFile.empty( ) )
        EEPROM.file = settingsFile.c_str( );
    if ( tty != nullptr && !ttyStream.begin( tty ) ) {
        fprintf( stderr, "testolomew: cannot open %s: %s\n", tty, strerror( errno ) );
        return 2;
    }
#ifdef NO_X11
    if ( headless == 0 ) {
        fprintf( stderr, "testolomew: built without X11 (make X=0): only --headless <frames> <out.ppm> runs\n" );
        return 2;
    }
#else
    if ( headless == 0 && !xwOpen( FRAME_W, FRAME_H, grab ) )
        return 2;
#endif
    signal( SIGINT, onSignal );
    signal( SIGTERM, onSignal );
    srand( 4 );
    Serial.onWrite = serialSink;

    // The strip of the controls along the bottom takes 30 of the 160 rows: off unless the saved settings say on
    // (controls / panel in the menu; set before setup() so a saved choice is applied over it).
    uiPanelOn = false;
    if ( tty != nullptr )
        magArray.liveFrames = true; // before setup(), as sim --live: the zero is restored as on a board
    setup( );
    magArray.useSimulatedFrames( );
    jOS.registerService( &world );
    if ( tty != nullptr ) {
        // sim.cpp's `@live` and `@link on`, less the oracle (a whole cold fit every tenth frame): the frames are
        // the MMCs' from the link, the other sensors absent; then tools/magdesk.py's `:sensors mmc`.
        world.live = true;
        world.on = false;
        for ( int i = 0; i < MAG_SENSOR_COUNT; i++ ) {
            if ( magSensorPlaces[ i ].type != MAG_MMC56X3 )
                magArray.setAbsent( i, "not on the live feed" );
            else
                magArray.setLinked( i );
            magArray.fresh[ i ] = false;
        }
        mmcLink.attach( &ttyStream );
        Serial.type( ":sensors mmc\r" );
    } else {
        world.strength = magLocator.knownStrength; // the world's magnet and board are the ones the locator believes in
        world.surfaceZ = magLocator.boardZ;
    }
    run( 50 ); // as sim.cpp boots: 50 ms of passes with nothing near, the boot zero check among them
    // --probe: the firmware checks its zero against its first frames (MAG_BASELINE_FRAMES of them, twice that at
    // most), and the real probe may be anywhere then: held a little over this app's icon it was taken into the
    // zero and never seen. Those frames go by with nothing near, as on a board switched on with the probe away.
    if ( probe != nullptr )
        run( 3 * MAG_BASELINE_FRAMES * ( MAG_FRAME_PERIOD_US / 1000 ) );
    else if ( tty == nullptr )
        probeOrbit( 0.1 * ORBIT_S ); // --still stays here: touching the board at row 6
    for ( const std::string& text : typed ) { // as a script of sim.cpp types: keys, or a verb (":ui root\r" is the Settings menu, ":ui open\r" Home)
        typeText( unescape( text ) );
        run( 300 );
    }

    if ( headless > 0 ) {
        // No window and no real clock: sim.cpp's own passes, 250 us of pretend time each, until the firmware has
        // sent that many whole frames (or a second a frame has gone by with fewer).
        const uint64_t began = simMicros, wall = wallUs( );
        const uint32_t first = display.framesTotal;
        while ( !quitNow && display.framesTotal - first < (uint32_t)headless && simMicros - began < (uint64_t)headless * 1000000u ) {
            if ( probe != nullptr )
                probeFromFile( probe );
            else if ( tty == nullptr && !still )
                probeOrbit( 0.1 * ORBIT_S + ( simMicros - began ) * 1e-6 );
            pass( );
        }
        const uint32_t frames = display.framesTotal - first;
        const double simS = ( simMicros - began ) * 1e-6, wallS = ( wallUs( ) - wall ) * 1e-6;
        const MagProbeFix& fix = magLocator.fix;
        const float off = hypotf( fix.rawMagnet.x - world.magnet.x, fix.rawMagnet.y - world.magnet.y );
        // (--probe with no probe: the firmware finding none is the right answer)
        const bool wrote = writePpm( ppm ), found = tty != nullptr || ( world.on ? fix.valid && off < 3.0f : probe != nullptr && !fix.valid );
        printf( "testolomew: %u frames in %.1f s simulated (%.1f fps), %.2f s of this machine's time (%.0f %% of one core live)\n", (unsigned)frames, simS, simS > 0 ? frames / simS : 0.0, wallS, simS > 0 ? 100.0 * wallS / simS : 0.0 );
        if ( probe != nullptr && world.on ) { // the point on the breadboard: where the file put it, and where the firmware has it
            const float length = world.tipMm >= 0.0f ? world.tipMm : magLocator.tipOffsetMm;
            const Vec3 tip = { world.magnet.x - length * world.shaft.x, world.magnet.y - length * world.shaft.y, world.magnet.z - length * world.shaft.z };
            const RowPlace put = rowGridPlace( &rowCounter.grid, tip ), got = rowGridPlace( &rowCounter.grid, fix.rawTip );
            printf( "testolomew: %s puts the point at row %.1f, %+.1f mm across, %.1f mm up, leaning %.0f; the firmware has it at row %.1f, %+.1f mm across, %.1f mm up, leaning %.0f\n", probe, put.along, put.acrossMm,
                    tip.z - magLocator.surfaceAt( tip.x, tip.y ), acosf( world.shaft.z ) * 180.0f / (float)M_PI, got.along, got.acrossMm, fix.rawTip.z - magLocator.surfaceAt( fix.rawTip.x, fix.rawTip.y ), fix.tiltDeg );
        }
        if ( probe != nullptr && !world.on )
            printf( "testolomew: no probe (%s says no fit, is older than %.1f s, or is not there); the firmware has %s\n", probe, PROBE_STALE_S, fix.valid ? "ONE ALL THE SAME" : "none" );
        else if ( tty == nullptr )
            printf( "testolomew: the probe is at %.1f %.1f, the fix %s%.1f %.1f (%.1f mm off), row %d %s\n", world.magnet.x, world.magnet.y, fix.valid ? "" : "NOT VALID, last ", fix.rawMagnet.x, fix.rawMagnet.y, off, rowCounter.reading.row,
                    rowCounter.reading.touching ? "touching" : "lifted" );
        else
            printf( "testolomew: %lu bytes from %s, %d of %d sensors answering\n", ttyStream.bytes, tty, magArray.sensorsOk( ), magArray.sensorCount( ) );
        printf( "testolomew: %s %s\n", wrote ? "wrote" : "COULD NOT WRITE", ppm );
        return frames == (uint32_t)headless && wrote && found ? 0 : 1;
    }

#ifndef NO_X11
    uint64_t last = wallUs( );
    const uint64_t began = simMicros;
    uint32_t shown = display.framesTotal - 1;
    bool toldSilent = false;
    slider = input.sliderPos;
    while ( !quitNow ) {
        // The firmware's clock follows the real one, a step at a time and never more than 50 ms: after a stall
        // it carries on from where it was.
        const uint64_t now = wallUs( ), step = now - last;
        last = now;
        simMicros += step < 50000u ? step : 50000u;
        XwEvent e;
        while ( xwNext( &e ) )
            onEvent( e );
        if ( probe != nullptr )
            probeFromFile( probe );
        else if ( tty == nullptr && !still )
            probeOrbit( 0.1 * ORBIT_S + ( simMicros - began ) * 1e-6 );
        jOS.serviceAll( );
        if ( display.framesTotal != shown ) { // a whole frame has reached the (pretend) panel
            shown = display.framesTotal;
            xwShow( simPanel );
        }
        if ( tty != nullptr && !toldSilent && ttyStream.bytes == 0 && simMicros - began > 3000000u ) {
            toldSilent = true;
            fprintf( stderr, "testolomew: nothing from %s in 3 s: the screen runs on with no sensors (is the ATtiny wired and streaming at 115200?)\n", tty );
        }
        usleep( LOOP_SLEEP_US );
    }
    settings.saveNow( ); // what the menu changed in the last moments
    xwClose( );
#endif
    return 0;
}
