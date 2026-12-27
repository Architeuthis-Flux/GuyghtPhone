// Semi: a semiconductor and electrodynamics simulator in two dimensions for the panel, after Brandon Li's
// SemiSim (https://brandonli.net/semisim/, https://github.com/StunningLlama/SemiSim, GPL-3): his materials,
// his constants, his way of stepping the fields and the two gases of carriers, and HIS FILE FORMAT (.semisim,
// version 1, as his web version reads and writes it), so a design goes from the panel to his page in a browser
// and back. It was first written again from the facts of his program; since 2026-12-25, when Kevin had his page's
// code and his source fetched, what the probes and the views read follows his code (fermi(), crossing(), scalar():
// his calcMiscFields, calcCurrent and render), and his example files are carried as they are. So this is a work
// made from his, under his licence: the GNU GPL, version 3 (examples/his/LICENSE.txt). It goes with its source, as here.
//
// This file is the world with no X and no drawing in it: the grid, the step, the sum that keeps charge and
// field to each other, what can be read off it, and the file. examples.h builds the scenarios, screen.h is
// the app's screens, semi.cpp the window, check_semi.cpp the check (`make check`, on the Mac as well).
//
// THE WORLD is N x N cells (N a power of two: 128 for a new design here, 256 for a file of his), each DS =
// 100 nm, with a conducting box round it and, if the boundary absorbs, a lossy layer BORDER cells deep inside
// the box. A cell holds a material (his 21). Ex lives on the edge to the cell at the right, Ey on the edge to
// the cell below, Hz on the corner shared with the three cells right and below (Yee's grid). Every conductor,
// a metal as much as silicon, is the same two gases: electrons (rho_n, a charge density, never positive) and
// holes (rho_p); a metal is the one with 5e20 of each to the cubic metre. Arrays are flat, a row after a row:
// cell (i, j), i across and j down, is [ j * N + i ]. (His files are a[i][j]: the file's code turns them.)
//
// ONE STEP (his desktop version 1.3's, which his web version's kernel takes the same arguments as):
//   Hz from the curl of E, with his small smoothing of Hz (HZ_DISSIPATION) and the absorber's loss;
//   the charges from the divergence of the currents of the step before, and generation R (K - n p);
//   Ex, Ey from the curl of H and the current, half-implicit in the conductivity so a metal cannot run away:
//   the current is diffusion + drift, the drift's density the logarithmic mean of the two cells' (so that no
//   current flows at equilibrium whatever the step in density), the field the electric one plus the source's
//   EMF plus the "chemical" force of a change of material (work function, intrinsic density: smoothed over a
//   reach of JUNCTION cells, as his). Above E_SAT the mobility falls as 1 / E.
// What is exact in vacuum is done the cheap way there, and with a small cache in mind (the board's is 512 KB,
// one array of a 128 world is 128 KB): the charges first, then one sweep down the grid for Hz, Ex and Ey
// together, with three constants in empty space and coefficients read only in the absorbing layer and where
// eps or mu is not 1 (coeffs() cuts each row into such runs), then the conducting edges from their lists.
// The absorbing layer's own charge and current are never stepped: Gauss's law gives them when they are asked for.
//
// CHARGE AND FIELD. The step keeps div( eps E ) = rho - dt div J exactly (the charge runs one step behind the
// field, by the order above: `pending`), but an edit does not, nor does rounding for ever. gauss() puts it
// right as his does, by adding the gradient of a potential to E: every 100 steps (his web version's count),
// after an edit, a load, a change of step. Mine takes the charge that is pending into the sum, so while the
// world merely runs there is nothing to correct and the sum is not solved at all; his corrects against the
// charge as it stands, which nudges E by one step's current each time. The sum (Poisson's, with eps on the
// edges) is solved by conjugate gradients, preconditioned with a V-cycle over grids of 2 x 2 cells made one
// (Poisson, below): it converges whatever is painted, and the check holds it to that.
//
// WHAT IS MINE AND NOT HIS: the absorber is BORDER = 12 cells and his 256-grid strength at either size (his
// formula gives 6 cells at 128), so the columns of icons hide only what cannot be painted. What the views and
// the probes read IS his (scalar(), fermi(), crossing(): from his web version's own code, electrodynamics.js
// calcMiscFields and render, read on 2026-12-25): a voltage probe reads the level a voltmeter would, the
// carriers' electrochemical potential, not the electric potential (so across a junction at rest it reads 0),
// and a current probe adds up what crosses its line without a sign.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

namespace semi {

const double PI = 3.14159265358979323846;
// His constants, as he writes them.
const double EPS0 = 8.85e-12, MU0 = 1.257e-6;
inline const double C0 = 1 / sqrt( EPS0 * MU0 );
const double KT = 4.11e-21, BETA = 1 / KT, E_CHARGE = 1.6e-19, M_ELECTRON = 9e-31;
const double Q_N = -E_CHARGE, Q_P = E_CHARGE;
const double MU_ELECTRON = 0.1400 * 1500, MU_HOLE = 0.5 * MU_ELECTRON;
const double D_ELECTRON = MU_ELECTRON / ( BETA * E_CHARGE ), D_HOLE = MU_HOLE / ( BETA * E_CHARGE );
const double EV = E_CHARGE;
const double NI_SEMI = 1e16, NI_METAL = 5e20;
const double W_SEMI = 4.7 * EV, EB_SEMI = 1.12 * EV, W_METAL = W_SEMI, EB_METAL = EB_SEMI;
const double W_METAL_HIGH = W_SEMI + 0.3 * EV, W_METAL_LOW = W_SEMI - 0.3 * EV;
const double RECOMBINATION_SEMI = 1e7 / NI_SEMI, RECOMBINATION_METAL = 1e8 / NI_SEMI, CROSS_SECTION = 1e-10;
inline const double ARRHENIUS = CROSS_SECTION * sqrt( 8 * KT / ( PI * M_ELECTRON / 2 ) );
inline const double EA_SEMI = -log( RECOMBINATION_SEMI / ARRHENIUS ), EA_METAL = -log( RECOMBINATION_METAL / ARRHENIUS );
const double DOPING = 5e19, DOPING_LIGHT = 1e19, DOPING_HEAVY = 2.5e20;
const double DIELECTRIC_EPS = 25.0, FERROMAGNET_MU = 250.0, STATIC_CHARGE = 10.0;  // (mu_r 250: his web version's; the desktop 1.3 has 25)
const double E_SAT = 5e5, MAX_EMF = 5e5, DEPTH = 1e-3, DS = 1e-7;
const int JUNCTION = 3, FILE_N = 256, BORDER = 12, GAUSS_EVERY = 100;
const double STEEP = 0.25;  // the most of a cell's carriers an edge passes in a step (the guard, at World::edge)
inline const double DT_MAX = 0.9 * DS / ( sqrt( 2.0 ) * C0 );
inline const double HZ_DISSIPATION = 0.01 * DS * DS / DT_MAX;
inline const double ABSORBING = 50 * C0 / ( FILE_N * DS );
const double KT_E = KT / E_CHARGE;  // the thermal voltage, 25.7 mV

// The materials, in his order: the place in it is the place in his list, the key is what a file says.
enum Type : uint8_t { EMF, SWITCH, METAL, METAL_HIGH_C, METAL_LOW_C, METAL_HIGH_W, METAL_LOW_W, SEMI, SEMI_P_TYPE, SEMI_N_TYPE, SEMI_HEAVY_P_TYPE, SEMI_HEAVY_N_TYPE,
                      SEMI_LIGHT_P_TYPE, SEMI_LIGHT_N_TYPE, DIELECTRIC, FERROMAGNET, POS_CHARGE, NEG_CHARGE, DECO, ABSORBER, VACUUM, TYPES };
const char* const KEY[ TYPES ] = { "EMF", "SWITCH", "METAL", "METAL_HIGH_C", "METAL_LOW_C", "METAL_HIGH_W", "METAL_LOW_W", "SEMI", "SEMI_P_TYPE", "SEMI_N_TYPE", "SEMI_HEAVY_P_TYPE", "SEMI_HEAVY_N_TYPE",
                                   "SEMI_LIGHT_P_TYPE", "SEMI_LIGHT_N_TYPE", "DIELECTRIC", "FERROMAGNET", "POS_CHARGE", "NEG_CHARGE", "DECO", "ABSORBER", "VACUUM" };
const char* const NAME[ TYPES ] = { "voltage source", "switch", "metal", "conductive metal", "resistive metal", "high-W metal", "low-W metal", "intrinsic", "P-type", "N-type", "P+ heavy", "N+ heavy",
                                    "P- light", "N- light", "dielectric", "ferromagnet", "+ charge", "- charge", "decoration", "absorber", "vacuum" };
inline bool isMetal( int t ) { return t <= METAL_LOW_W; }  // his isConducting: source, switch and the five metals
inline bool isSemi( int t ) { return t >= SEMI && t <= SEMI_LIGHT_N_TYPE; }

struct Material {  // one cell's, with his fifteen names: all of it goes to the file, none of it is worked out from `type` on a load
    uint8_t type = VACUUM;
    bool modified = false;
    int activated = 1, conducting = 0, semiconducting = 0;
    double emf = 0, emf_direction = 0, eps_r = 1, mu_r = 1, rho_back = 0, ni = 0, W = 0, Eb = 0, Ea = 0, absorptivity = 0;
    bool operator==( const Material& o ) const {
        return type == o.type && modified == o.modified && activated == o.activated && conducting == o.conducting && semiconducting == o.semiconducting && emf == o.emf && emf_direction == o.emf_direction &&
               eps_r == o.eps_r && mu_r == o.mu_r && rho_back == o.rho_back && ni == o.ni && W == o.W && Eb == o.Eb && Ea == o.Ea && absorptivity == o.absorptivity;
    }
    bool operator!=( const Material& o ) const { return !( *this == o ); }
};
// A material as it is when painted (his initializeMaterial). A source's strength is a field, V/m, along `direction` (radians: 0 to the right, pi/2 down).
inline Material made( int type, double emf = 0, double direction = 0 ) {
    Material m;
    m.type = uint8_t( type );
    if ( isMetal( type ) )
        m.conducting = 1, m.ni = type == METAL_HIGH_C ? 2.5 * NI_METAL : type == METAL_LOW_C ? 0.25 * NI_METAL : NI_METAL, m.W = type == METAL_HIGH_W ? W_METAL_HIGH : type == METAL_LOW_W ? W_METAL_LOW : W_METAL, m.Eb = EB_METAL, m.Ea = EA_METAL;
    else if ( isSemi( type ) )
        m.conducting = m.semiconducting = 1, m.ni = NI_SEMI, m.W = W_SEMI, m.Eb = EB_SEMI, m.Ea = EA_SEMI;
    static const double DOPE[ 6 ] = { -DOPING, DOPING, -DOPING_HEAVY, DOPING_HEAVY, -DOPING_LIGHT, DOPING_LIGHT };
    if ( type >= SEMI_P_TYPE && type <= SEMI_LIGHT_N_TYPE )
        m.rho_back = DOPE[ type - SEMI_P_TYPE ] * E_CHARGE;
    if ( type == EMF )
        m.emf = emf, m.emf_direction = direction;
    if ( type == DIELECTRIC )
        m.eps_r = DIELECTRIC_EPS;
    if ( type == FERROMAGNET )
        m.mu_r = FERROMAGNET_MU;
    if ( type == POS_CHARGE || type == NEG_CHARGE )
        m.rho_back = type == POS_CHARGE ? STATIC_CHARGE : -STATIC_CHARGE;
    return m;
}
// How deep into the absorbing layer a cell of an n-grid is: 0 outside it, 1 at the box, more in a corner (his constructBoundary).
inline double absorberDepth( int n, int i, int j ) {
    double dx = double( std::max( 0, BORDER - std::min( i, n - 1 - i ) ) ) / BORDER, dy = double( std::max( 0, BORDER - std::min( j, n - 1 - j ) ) ) / BORDER;
    return sqrt( dx * dx + dy * dy );
}
inline Material absorber( double depth ) {
    Material m;
    m.type = ABSORBER, m.eps_r = m.mu_r = exp( log( 10.0 ) * depth ), m.absorptivity = 1;
    return m;
}

// His logarithmic mean of two densities, ( x - y ) / ln( x / y ); nothing where either is not there. Where the two are within a tenth of
// each other it is worked out from its series in d = ( x - y ) / ( x + y ), which costs no logarithm and no root and is the same number to
// twelve figures (his own short cut there, 2/3 sqrt( x y ) + ( x + y ) / 6 under a thousandth, is the same series cut after d^2).
inline double logmean( double x, double y ) {
    if ( x <= 0 || y <= 0 )
        return 0;
    const double s = x + y, d = ( x - y ) / s, d2 = d * d;
    if ( d2 < 0.0025 )
        return 0.5 * s * ( 1 - d2 * ( 1.0 / 3 + d2 * ( 4.0 / 45 + d2 * ( 44.0 / 945 ) ) ) );
    return ( x - y ) / log( x / y );
}

// ---- Poisson's sum ----
// M x = b, where ( M x ) of a cell is the sum over its four edges of w ( x - x beside it ), w the edge's eps_r,
// and x is 0 on the box (the outermost cells). Conjugate gradients, with one V-cycle as the preconditioner: a
// level's cells are 2 x 2 of the finer one's made one, an edge between two of them the sum of the finer edges
// that cross (halved: the cells are twice as far apart), smoothed by Gauss-Seidel in two colours, forward on the
// way down and backward on the way up so the whole cycle is symmetric. Every level has a rim of one cell of
// nothing round it (x = 0, w = 0), so no loop asks where the edge is.
struct Poisson {
    struct Level {
        int n = 0, s = 0;                      // cells across; the rim's stride, n + 2
        std::vector<double> wx, wy, d, x, b;   // the edge to the right, the edge below, their sum at a cell (0: not a cell of the sum), the cycle's own x and b
    };
    std::vector<Level> L;
    std::vector<double> X, R, P, Q;
    int n = 0;

    void build( int N, const double* epsx, const double* epsy ) {  // the edges' eps, [ j * N + i ]
        n = N;
        L.clear( );
        for ( int m = N; m >= 2; m /= 2 ) {
            Level l;
            l.n = m, l.s = m + 2;
            l.wx.assign( size_t( l.s * l.s ), 0 ), l.wy = l.d = l.x = l.b = l.wx;
            L.push_back( l );
        }
        Level& f = L[ 0 ];
        for ( int j = 1; j < N - 1; j++ )
            for ( int i = 1; i < N - 1; i++ ) {
                int c = j * N + i, k = ( j + 1 ) * f.s + i + 1;
                double e = epsx[ c ] / EPS0, w = epsx[ c - 1 ] / EPS0, s = epsy[ c ] / EPS0, o = epsy[ c - N ] / EPS0;
                f.d[ size_t( k ) ] = e + w + s + o;
                f.wx[ size_t( k ) ] = i < N - 2 ? e : 0, f.wy[ size_t( k ) ] = j < N - 2 ? s : 0;  // (an edge to the box is in d only: x is 0 there)
            }
        for ( size_t l = 1; l < L.size( ); l++ ) {
            Level &a = L[ l - 1 ], &b = L[ l ];
            for ( int J = 0; J < b.n; J++ )
                for ( int I = 0; I < b.n; I++ ) {
                    size_t k = size_t( ( J + 1 ) * b.s + I + 1 ), q = size_t( ( 2 * J + 1 ) * a.s + 2 * I + 1 ), r = q + 1, u = q + size_t( a.s ), v = u + 1;  // the four finer cells: q r over u v
                    b.wx[ k ] = 0.5 * ( a.wx[ r ] + a.wx[ v ] ), b.wy[ k ] = 0.5 * ( a.wy[ u ] + a.wy[ v ] );
                    b.d[ k ] = 0.5 * ( a.d[ q ] + a.d[ r ] + a.d[ u ] + a.d[ v ] - 2 * ( a.wx[ q ] + a.wx[ u ] + a.wy[ q ] + a.wy[ r ] ) );
                }
        }
        size_t all = size_t( f.s * f.s );
        X.assign( all, 0 ), R = P = Q = X;
    }
    static void sweep( Level& l, int colour ) {
        const int s = l.s;
        const double *wx = l.wx.data( ), *wy = l.wy.data( ), *d = l.d.data( ), *b = l.b.data( );
        double* x = l.x.data( );
        for ( int j = 1; j <= l.n; j++ )
            for ( int i = 1 + ( ( j + colour ) & 1 ), k = j * s + i; i <= l.n; i += 2, k += 2 )
                if ( d[ k ] > 0 )
                    x[ k ] = ( b[ k ] + wx[ k ] * x[ k + 1 ] + wx[ k - 1 ] * x[ k - 1 ] + wy[ k ] * x[ k + s ] + wy[ k - s ] * x[ k - s ] ) / d[ k ];
    }
    static void apply( const Level& l, const double* x, double* out ) {  // out = M x
        const int s = l.s;
        const double *wx = l.wx.data( ), *wy = l.wy.data( ), *d = l.d.data( );
        for ( int j = 1; j <= l.n; j++ )
            for ( int i = 1, k = j * s + 1; i <= l.n; i++, k++ )
                out[ k ] = d[ k ] * x[ k ] - wx[ k ] * x[ k + 1 ] - wx[ k - 1 ] * x[ k - 1 ] - wy[ k ] * x[ k + s ] - wy[ k - s ] * x[ k - s ];
    }
    void cycle( size_t at ) {  // L[ at ].x = about M^-1 L[ at ].b
        Level& f = L[ at ];
        std::fill( f.x.begin( ), f.x.end( ), 0.0 );
        if ( at + 1 == L.size( ) ) {
            for ( int n_ = 0; n_ < 4; n_++ )
                sweep( f, 0 ), sweep( f, 1 );
            for ( int n_ = 0; n_ < 4; n_++ )
                sweep( f, 1 ), sweep( f, 0 );
            return;
        }
        sweep( f, 0 ), sweep( f, 1 );
        Level& c = L[ at + 1 ];
        const int s = f.s;
        const double *wx = f.wx.data( ), *wy = f.wy.data( ), *d = f.d.data( ), *x = f.x.data( ), *b = f.b.data( );
        auto left = [ & ]( int k ) { return b[ k ] - ( d[ k ] * x[ k ] - wx[ k ] * x[ k + 1 ] - wx[ k - 1 ] * x[ k - 1 ] - wy[ k ] * x[ k + s ] - wy[ k - s ] * x[ k - s ] ); };
        for ( int J = 0; J < c.n; J++ )
            for ( int I = 0; I < c.n; I++ ) {
                int q = ( 2 * J + 1 ) * s + 2 * I + 1;
                c.b[ size_t( ( J + 1 ) * c.s + I + 1 ) ] = left( q ) + left( q + 1 ) + left( q + s ) + left( q + s + 1 );
            }
        cycle( at + 1 );
        for ( int J = 0; J < c.n; J++ )
            for ( int I = 0; I < c.n; I++ ) {
                size_t q = size_t( ( 2 * J + 1 ) * s + 2 * I + 1 );
                double v = c.x[ size_t( ( J + 1 ) * c.s + I + 1 ) ];
                f.x[ q ] += v, f.x[ q + 1 ] += v, f.x[ q + size_t( s ) ] += v, f.x[ q + size_t( s ) + 1 ] += v;
            }
        for ( size_t k = 0; k < f.d.size( ); k++ )  // (what is not a cell of the sum stays 0)
            if ( f.d[ k ] <= 0 )
                f.x[ k ] = 0;
        sweep( f, 1 ), sweep( f, 0 );
    }
    // x (as it comes: the start) brought to where no cell's | b - M x | is over `enough`, or `most` turns done. -> the turns; *left: the worst cell's at the end
    int solve( const double* b, double* x, double enough, int most, double* left = nullptr ) {
        Level& f = L[ 0 ];
        const int s = f.s;
        auto in = [ & ]( int i, int j ) { return size_t( ( j + 1 ) * s + i + 1 ); };
        for ( int j = 0; j < n; j++ )
            for ( int i = 0; i < n; i++ )
                X[ in( i, j ) ] = f.d[ in( i, j ) ] > 0 ? x[ j * n + i ] : 0;
        apply( f, X.data( ), Q.data( ) );
        double worst = 0, rz = 0;
        for ( int j = 0; j < n; j++ )
            for ( int i = 0; i < n; i++ ) {
                size_t k = in( i, j );
                R[ k ] = f.d[ k ] > 0 ? b[ j * n + i ] - Q[ k ] : 0, worst = std::max( worst, fabs( R[ k ] ) );
            }
        int turns = 0;
        for ( ; turns < most && worst > enough; turns++ ) {
            f.b = R;
            cycle( 0 );
            double now = 0, pq = 0;
            for ( size_t k = 0; k < R.size( ); k++ )
                now += R[ k ] * f.x[ k ];
            double beta = turns ? now / rz : 0;
            rz = now;
            for ( size_t k = 0; k < R.size( ); k++ )
                P[ k ] = f.x[ k ] + beta * P[ k ];
            apply( f, P.data( ), Q.data( ) );
            for ( size_t k = 0; k < R.size( ); k++ )
                pq += f.d[ k ] > 0 ? P[ k ] * Q[ k ] : 0;
            if ( !( pq > 0 ) )
                break;
            double alpha = rz / pq;
            worst = 0;
            for ( size_t k = 0; k < R.size( ); k++ )
                if ( f.d[ k ] > 0 )
                    X[ k ] += alpha * P[ k ], R[ k ] -= alpha * Q[ k ], worst = std::max( worst, fabs( R[ k ] ) );
        }
        for ( int j = 0; j < n; j++ )
            for ( int i = 0; i < n; i++ )
                x[ j * n + i ] = X[ in( i, j ) ];
        if ( left )
            *left = worst;
        return turns;
    }
};

// ---- what can be shown: his lists, in his order (the place is what a file's gui_view and gui_view_vec say) ----
enum { S_NONE, S_E, S_B, S_CHARGE, S_CURRENT, S_H, S_POTENTIAL, S_ENERGY, S_ELECTRONS, S_HOLES, S_COMBINED, S_BACKGROUND, S_HEAT, S_ENTROPY, S_ELECTRON_POT, S_HOLE_POT, S_AVERAGE_POT, S_RECOMBINATION, S_LIGHT, SCALARS };
enum { V_NONE, V_E, V_D, V_ELECTRON_CURRENT, V_HOLE_CURRENT, V_CURRENT, V_EMF, V_POYNTING, VECTORS };
struct View {
    const char* name;
    const char* unit;
    double scale;  // what shows at full strength at his brightness of -10 (his render(): each view's own factor)
    int bright;    // the brightness that suits what the designs here hold: what picking the view sets (a file's own stands)
};
// (H is shown in A/m, his in tesla as mu0 H; "light" and "recombination" are pairs lost a second and cubic metre; heat and entropy are W/m3.)
const View SCALAR[ SCALARS ] = { { "none", "", 1, -10 }, { "E field", "V/m", 1e5, -16 }, { "B field", "T", 1e-5, -33 }, { "charge", "C/m3", 1, -18 }, { "current", "A/m2", 1e7, -33 }, { "H field", "A/m", 1e-5 / MU0, -33 },
                                 { "potential", "V", 1, -7 }, { "energy", "J/m3", 1, -10 }, { "electrons", "C/m3", 1, -20 }, { "holes", "C/m3", 1, -20 }, { "electrons+holes", "C/m3", 1, 0 },
                                 { "background", "C/m3", 1, -20 }, { "heat", "W/m3", 1e12, -30 }, { "entropy", "W/m3", 1e12, -30 }, { "electron pot.", "V", 1, -7 }, { "hole pot.", "V", 1, -7 },
                                 { "average pot.", "V", 1, -7 }, { "recombination", "/m3s", 1e30, 5 }, { "emitted light", "/m3s", 1e30, 5 } };
// A vector view has no factor of its own in his page: an arrow is as strong as 0.1 sqrt( 0.01 x 10^( ( brightness + 5 ) / 5 ) x its size ).
const View VECTOR[ VECTORS ] = { { "none", "", 1, -5 }, { "E field", "V/m", 1, -13 }, { "D field", "C/m2", 1, 42 }, { "electron current", "A/m2", 1, -31 }, { "hole current", "A/m2", 1, -31 },
                                 { "total current", "A/m2", 1, -31 }, { "EMF", "V/m", 1, -13 }, { "Poynting", "W/m2", 1, -27 } };
inline double scalarGain( int view, int bright ) { return 10 * pow( 10.0, bright / 10.0 ) / SCALAR[ view ].scale; }  // times a reading: 1 is full colour
inline double vectorStrength( double size, int bright ) { return 0.1 * sqrt( 0.01 * pow( 10.0, ( bright + 5 ) / 5.0 ) * size ); }  // 1 is a full arrow
const int BRIGHT = -10, BRIGHT_VEC = -5;  // his page's, for a new design

struct Probe {  // a voltage probe, or the ground: a cell
    int x, y;
    double potential;  // the electric potential there, against the ground's (volts( )): what the check reasons with
    double level = 0;  // HIS reading, as a file holds it: the carriers' electrochemical potential there (fermi( )), not against anything; not a number where nothing conducts
};
struct Clamp {  // a current probe: from a cell to a cell, across a wire. `current`, in amperes for a DEPTH of 1 mm, is what crosses it from the right of the way 1 -> 2 to its left: dragged down across a wire, what flows to the right
    int x1, y1, x2, y2;
    double current;
    double flow = 0;  // HIS reading, as a file holds it: the sizes of the currents across the cells' sides along the line, added up, in A for a metre of depth (crossing( )); never negative
};

struct World {
    int N = 0;
    std::vector<Material> mat;
    std::vector<double> Ex, Ey, Hz, rho_n, rho_p, rho_abs, rho_back, rho_free, Jx_n, Jy_n, Jx_p, Jy_p, Jx_abs, Jy_abs;  // what a file holds
    std::vector<double> phi;                                                                                           // the potential, for showing (potential( ))
    std::vector<double> cond, K, R, mob, F0n, F0p, E0n, E0p, Eas, rawN, rawP, hA, hB, hC, epsx, epsy, aAx, aBx, aAy, aBy, sAx, sAy, dnx, dpx, dny, dpy, emx, emy, fnx, fpx, fny, fpy, scratch;
    std::vector<uint8_t> kx, ky;       // an edge: 0 nothing conducts across it, 1 the absorber's, 2 a conductor's
    std::vector<uint8_t> look;         // what a cell looks like: its material's place, or TYPES for a switch that is open (for the picture: a cell's Material is a hundred bytes)
    std::vector<int> carriers;         // the cells whose charges a step works out: those that conduct
    std::vector<int> condX, condY;     // the edges a conductor's current crosses, in the order a step goes through them
    struct Run {                       // corners or edges of one row, [from, to), all of one kind: 0 as in empty space, 1 by their own coefficients, 2 a conductor's (done from the lists)
        int from, to, kind;
    };
    std::vector<Run> runsH, runsX, runsY;
    std::vector<int> rowH, rowX, rowY;  // where each row's runs begin
    std::vector<double> rowA, rowB;     // two rows of Hz as they were, with a cell of nothing at either end (its smoothing wants the old values)
    Poisson sum;
    std::vector<Probe> probes;
    std::vector<Clamp> clamps;
    bool grounded = false;
    Probe ground = { 0, 0, 0 };
    double time = 0, dt = 0;
    long steps = 0;
    int resting = 0;     // steps still to go of coming to rest (rest( ), below)
    int gaussTurns = 0;  // turns of the sum the last gauss( ) took (0: there was nothing to put right)
    // what his page's controls say, and a file keeps (gui_*)
    bool paused = false, tooltip = true, textBg = true, colours = true, absorbing = true;
    int view = S_NONE, viewVec = V_NONE, vecMode = 0, simspeed = 20, perFrame = 25, bright = BRIGHT, brightVec = BRIGHT_VEC;
    std::string description = "Description of simulation scenario";
    int dx0 = 1 << 30, dy0 = 0, dx1 = -1, dy1 = 0;  // the cells changed since the last settle( ), a rectangle (dx1 < dx0: none)

    explicit World( int n = 128 ) { size( n ); }
    int at( int i, int j ) const { return j * N + i; }
    bool inside( int i, int j ) const { return i >= BORDER && j >= BORDER && i < N - BORDER && j < N - BORDER; }  // where a design is: what can be painted
    const Material& m( int i, int j ) const { return mat[ size_t( j * N + i ) ]; }

    void size( int n ) {  // an empty world of n x n
        N = n;
        size_t all = size_t( n * n );
        mat.assign( all, Material( ) );
        for ( auto* a : { &Ex, &Ey, &Hz, &rho_n, &rho_p, &rho_abs, &rho_back, &rho_free, &Jx_n, &Jy_n, &Jx_p, &Jy_p, &Jx_abs, &Jy_abs, &phi, &cond, &K, &R, &F0n, &F0p, &E0n, &E0p, &Eas, &rawN, &rawP, &hA, &hB, &hC, &epsx, &epsy, &aAx, &aBx,
                         &aAy, &aBy, &sAx, &sAy, &dnx, &dpx, &dny, &dpy, &emx, &emy, &fnx, &fpx, &fny, &fpy, &scratch } )
            a->assign( all, 0 );
        mob.assign( all, 1 ), kx.assign( all, 0 ), ky.assign( all, 0 ), look.assign( all, VACUUM ), rowA.assign( size_t( n + 2 ), 0 ), rowB = rowA;
        probes.clear( ), clamps.clear( ), grounded = false, time = 0, steps = 0;
        dt = DT_MAX * simspeed / 20.0;
        boundary( );
        rebuild( 0, 0, n - 1, n - 1 );
        dx1 = -1, dx0 = 1 << 30;
    }
    void boundary( ) {  // the absorbing layer put round the world, or taken away
        for ( int j = 0; j < N; j++ )
            for ( int i = 0; i < N; i++ ) {
                double depth = absorberDepth( N, i, j );
                Material& c = mat[ size_t( at( i, j ) ) ];
                if ( absorbing && depth > 0 )
                    c = absorber( depth );
                else if ( c.type == ABSORBER )
                    c = Material( );
            }
        touch( 0, 0 ), touch( N - 1, N - 1 );
    }
    void touch( int i, int j ) {
        if ( dx1 < dx0 )
            dx0 = dx1 = i, dy0 = dy1 = j;
        else
            dx0 = std::min( dx0, i ), dy0 = std::min( dy0, j ), dx1 = std::max( dx1, i ), dy1 = std::max( dy1, j );
    }
    bool changed( ) const { return dx1 >= dx0; }

    // A cell given a material. Only inside (the box and the absorber are not painted). -> whether it changed
    bool put( int i, int j, const Material& to ) {
        if ( !inside( i, j ) )
            return false;
        size_t c = size_t( at( i, j ) );
        if ( mat[ c ] == to )
            return false;
        if ( mat[ c ].type != to.type ) {  // another material: its carriers are filled in as it rests (settle( )), and the currents across its edges were the old one's
            rho_n[ c ] = rho_p[ c ] = rho_abs[ c ] = 0;
            for ( auto* a : { &Jx_n, &Jx_p, &Jx_abs } )
                ( *a )[ c ] = ( *a )[ c - 1 ] = 0;
            for ( auto* a : { &Jy_n, &Jy_p, &Jy_abs } )
                ( *a )[ c ] = ( *a )[ c - size_t( N ) ] = 0;
        }
        mat[ c ] = to;
        touch( i, j );
        return true;
    }
    // What was changed is taken into the step's numbers, and field and charge put to each other again. Once a frame, not once a cell.
    bool settle( ) {
        if ( !changed( ) )
            return false;
        rebuild( dx0, dy0, dx1, dy1 );
        dx1 = -1, dx0 = 1 << 30;
        gauss( );
        return true;
    }
    void setSpeed( int speed ) {  // his "step size", 0 to 20
        simspeed = speed < 0 ? 0 : speed > 20 ? 20 : speed;
        dt = DT_MAX * simspeed / 20.0;
        coeffs( );
        gauss( );  // (the charge that is pending is J times the step: with another step, another sum)
    }
    void setBoundary( bool absorb ) {
        absorbing = absorb;
        boundary( );
        settle( );
    }
    void zeroFields( ) {  // his "set fields to zero": no field, no current, every conductor as it rests, time 0
        for ( auto* a : { &Ex, &Ey, &Hz, &rho_n, &rho_p, &rho_abs, &Jx_n, &Jy_n, &Jx_p, &Jy_p, &Jx_abs, &Jy_abs, &phi } )
            std::fill( a->begin( ), a->end( ), 0.0 );
        time = 0, steps = 0;
        rebuild( 0, 0, N - 1, N - 1 );
        dx1 = -1, dx0 = 1 << 30;
        gauss( );
    }

    // The step's numbers for the cells (x0, y0)..(x1, y1) and those their change reaches (his updateAllMaterials, a part of the grid at a time).
    void rebuild( int x0, int y0, int x1, int y1 ) {
        const int n = N, reach = JUNCTION + 1;
        x0 = std::max( 0, x0 - reach ), y0 = std::max( 0, y0 - reach ), x1 = std::min( n - 1, x1 + reach ), y1 = std::min( n - 1, y1 + reach );
        for ( int j = y0; j <= y1; j++ )
            for ( int i = x0; i <= x1; i++ ) {
                size_t c = size_t( j * n + i );
                const Material& a = mat[ c ];
                cond[ c ] = a.conducting * a.activated != 0 && a.ni > 0;
                look[ c ] = a.type == SWITCH && !a.activated ? uint8_t( TYPES ) : a.type;
                rho_back[ c ] = a.rho_back;
                if ( cond[ c ] != 0 )
                    rawN[ c ] = -a.W - KT * log( a.ni ), rawP[ c ] = a.W - KT * log( a.ni );  // his computeFreeEnergy, simplified: F0 = E0 - TS
                else if ( a.type != SWITCH )
                    rho_n[ c ] = rho_p[ c ] = 0;  // (an open switch keeps its carriers)
                if ( cond[ c ] == 0 )
                    mob[ c ] = 1;
            }
        for ( int j = y0; j <= y1; j++ )  // the junctions smoothed: each conducting cell takes the mean of those it reaches in JUNCTION steps through conducting cells
            for ( int i = x0; i <= x1; i++ ) {
                size_t c = size_t( j * n + i );
                if ( cond[ c ] == 0 ) {
                    K[ c ] = R[ c ] = F0n[ c ] = F0p[ c ] = E0n[ c ] = E0p[ c ] = 0;
                    continue;
                }
                int8_t far[ 49 ];
                memset( far, -1, sizeof far );
                far[ 24 ] = 0;
                double sn = rawN[ c ], sp = rawP[ c ], sa = mat[ c ].Ea, sw = mat[ c ].W, sb = mat[ c ].Eb;
                int count = 1;
                for ( int s = 0; s < JUNCTION; s++ )
                    for ( int v = -s; v <= s; v++ )
                        for ( int u = -s; u <= s; u++ )
                            if ( far[ ( v + 3 ) * 7 + u + 3 ] == s )
                                for ( int b = -1; b <= 1; b++ )
                                    for ( int a = -1; a <= 1; a++ ) {
                                        int x = i + u + a, y = j + v + b;
                                        int8_t& f = far[ ( v + b + 3 ) * 7 + u + a + 3 ];
                                        if ( f >= 0 || x < 0 || y < 0 || x >= n || y >= n || cond[ size_t( y * n + x ) ] == 0 )
                                            continue;
                                        f = int8_t( s + 1 ), count++;
                                        sn += rawN[ size_t( y * n + x ) ], sp += rawP[ size_t( y * n + x ) ], sa += mat[ size_t( y * n + x ) ].Ea, sw += mat[ size_t( y * n + x ) ].W, sb += mat[ size_t( y * n + x ) ].Eb;
                                    }
                F0n[ c ] = sn / count, F0p[ c ] = sp / count, Eas[ c ] = sa / count, E0n[ c ] = ( -sw + 0.5 * sb ) / count, E0p[ c ] = ( sw + 0.5 * sb ) / count;  // (E0: his energies without the entropy part, for the heat view)
                K[ c ] = exp( -BETA * ( F0n[ c ] + F0p[ c ] ) ), R[ c ] = ARRHENIUS * exp( -Eas[ c ] );
            }
        for ( int j = y0; j <= y1; j++ )
            for ( int i = x0; i <= x1; i++ ) {
                size_t c = size_t( j * n + i );
                if ( rho_n[ c ] == 0 && rho_p[ c ] == 0 && K[ c ] > 0 ) {  // as it rests: neutral, and n p = K
                    double B = rho_back[ c ] / E_CHARGE, big = 0.5 * ( fabs( B ) + sqrt( B * B + 4 * K[ c ] ) ), small = K[ c ] / big;
                    rho_n[ c ] = -E_CHARGE * ( B > 0 ? big : small ), rho_p[ c ] = E_CHARGE * ( B > 0 ? small : big );
                }
                rho_free[ c ] = rho_abs[ c ] + rho_n[ c ] + rho_p[ c ] + rho_back[ c ];
            }
        for ( int j = std::max( 0, y0 - 1 ); j <= y1; j++ )  // the edges and corners of those cells
            for ( int i = std::max( 0, x0 - 1 ); i <= x1; i++ ) {
                size_t c = size_t( j * n + i );
                const Material& a = mat[ c ];
                if ( i < n - 1 ) {
                    const Material& b = mat[ c + 1 ];
                    bool on = cond[ c ] != 0 && cond[ c + 1 ] != 0;
                    epsx[ c ] = EPS0 * 0.5 * ( a.eps_r + b.eps_r );
                    sAx[ c ] = std::min( layer( c ), layer( c + 1 ) ) * epsx[ c ] * ABSORBING;
                    double emf = 0.5 * ( a.emf * cos( a.emf_direction ) * a.activated + b.emf * cos( b.emf_direction ) * b.activated );
                    emx[ c ] = on ? emf : 0, dnx[ c ] = on ? -( F0n[ c + 1 ] - F0n[ c ] ) / DS / Q_N : 0, dpx[ c ] = on ? -( F0p[ c + 1 ] - F0p[ c ] ) / DS / Q_P : 0;
                    kx[ c ] = on ? 2 : sAx[ c ] > 0 ? 1 : 0;
                    if ( !on )
                        Jx_n[ c ] = Jx_p[ c ] = 0;
                    if ( kx[ c ] == 0 )
                        Jx_abs[ c ] = 0;
                }
                if ( j < n - 1 ) {
                    const Material& b = mat[ c + size_t( n ) ];
                    bool on = cond[ c ] != 0 && cond[ c + size_t( n ) ] != 0;
                    epsy[ c ] = EPS0 * 0.5 * ( a.eps_r + b.eps_r );
                    sAy[ c ] = std::min( layer( c ), layer( c + size_t( n ) ) ) * epsy[ c ] * ABSORBING;
                    double emf = 0.5 * ( a.emf * sin( a.emf_direction ) * a.activated + b.emf * sin( b.emf_direction ) * b.activated );
                    emy[ c ] = on ? emf : 0, dny[ c ] = on ? -( F0n[ c + size_t( n ) ] - F0n[ c ] ) / DS / Q_N : 0, dpy[ c ] = on ? -( F0p[ c + size_t( n ) ] - F0p[ c ] ) / DS / Q_P : 0;
                    ky[ c ] = on ? 2 : sAy[ c ] > 0 ? 1 : 0;
                    if ( !on )
                        Jy_n[ c ] = Jy_p[ c ] = 0;
                    if ( ky[ c ] == 0 )
                        Jy_abs[ c ] = 0;
                }
            }
        coeffs( );
        drive( );
        sum.build( n, epsx.data( ), epsy.data( ) );
    }
    double layer( size_t c ) const { return cond[ c ] != 0 ? 0 : mat[ c ].absorptivity; }  // how much a cell absorbs (a cell that conducts does not: his page makes no such cell)
    // What a step multiplies by, for the step as long as it now is; the cells and edges that hold carriers; and each row cut into runs of one kind, so that
    // the step's one sweep does empty space with three constants and reads coefficients only in the layer round the world and where eps or mu is not 1.
    void coeffs( ) {
        const int n = N;
        const double b0 = dt / ( EPS0 * DS ), hB0 = dt / ( DS * MU0 ), hC0 = HZ_DISSIPATION * dt / ( DS * DS );
        carriers.clear( ), condX.clear( ), condY.clear( );
        for ( int j = 0; j < n; j++ )
            for ( int i = 0; i < n; i++ ) {
                size_t c = size_t( j * n + i );
                if ( i < n - 1 && j < n - 1 ) {
                    const Material &a = mat[ c ], &b = mat[ c + 1 ], &d = mat[ c + size_t( n ) ], &e = mat[ c + size_t( n ) + 1 ];
                    double mu = 0.25 * MU0 * ( a.mu_r + b.mu_r + d.mu_r + e.mu_r ), loss = 0.5 * dt * 0.25 * ( layer( c ) + layer( c + 1 ) + layer( c + size_t( n ) ) + layer( c + size_t( n ) + 1 ) ) * ABSORBING;
                    hA[ c ] = ( 1 - loss ) / ( 1 + loss ), hB[ c ] = dt / ( DS * mu * ( 1 + loss ) );
                    hC[ c ] = i >= 1 && j >= 1 && i < n - 2 && j < n - 2 ? HZ_DISSIPATION * dt / ( DS * DS * ( 1 + loss ) ) : 0;  // (his smoothing of Hz stops a corner short of the box)
                }
                if ( i < n - 1 ) {
                    double loss = 0.5 * dt * sAx[ c ] / epsx[ c ];
                    aAx[ c ] = ( 1 - loss ) / ( 1 + loss ), aBx[ c ] = dt / ( epsx[ c ] * DS * ( 1 + loss ) );
                }
                if ( j < n - 1 ) {
                    double loss = 0.5 * dt * sAy[ c ] / epsy[ c ];
                    aAy[ c ] = ( 1 - loss ) / ( 1 + loss ), aBy[ c ] = dt / ( epsy[ c ] * DS * ( 1 + loss ) );
                }
                if ( i < n - 1 && j >= 1 && j < n - 1 && kx[ c ] == 2 )
                    condX.push_back( int( c ) );
                if ( j < n - 1 && i >= 1 && i < n - 1 && ky[ c ] == 2 )
                    condY.push_back( int( c ) );
                if ( i >= 1 && j >= 1 && i < n - 1 && j < n - 1 && cond[ c ] != 0 )
                    carriers.push_back( int( c ) );
            }
        auto cut = [ & ]( std::vector<Run>& out, std::vector<int>& row, int j0, int j1, int i0, int i1, auto kind ) {
            out.clear( ), row.assign( size_t( n + 1 ), 0 );
            for ( int j = 0; j < n; j++ ) {
                row[ size_t( j ) ] = int( out.size( ) );
                for ( int i = i0; i < i1 && j >= j0 && j < j1; ) {
                    const int from = i, k = kind( size_t( j * n + i ) );
                    while ( i < i1 && kind( size_t( j * n + i ) ) == k )
                        i++;
                    out.push_back( { j * n + from, j * n + i, k } );
                }
            }
            row[ size_t( n ) ] = int( out.size( ) );
        };
        cut( runsH, rowH, 0, n - 1, 0, n - 1, [ & ]( size_t c ) { return hA[ c ] == 1 && hB[ c ] == hB0 && hC[ c ] == hC0 ? 0 : 1; } );
        cut( runsX, rowX, 1, n - 1, 0, n - 1, [ & ]( size_t c ) { return kx[ c ] == 2 ? 2 : aAx[ c ] == 1 && aBx[ c ] == b0 ? 0 : 1; } );
        cut( runsY, rowY, 0, n - 1, 1, n - 1, [ & ]( size_t c ) { return ky[ c ] == 2 ? 2 : aAy[ c ] == 1 && aBy[ c ] == b0 ? 0 : 1; } );
    }
    // What drives each gas across an edge besides E: the change of material, and the source's EMF unless the world is coming to rest.
    void drive( ) {
        const double on = resting > 0 ? 0 : 1;
        for ( size_t c = 0; c < fnx.size( ); c++ )
            fnx[ c ] = dnx[ c ] + on * emx[ c ], fpx[ c ] = dpx[ c ] + on * emx[ c ], fny[ c ] = dny[ c ] + on * emy[ c ], fpy[ c ] = dpy[ c ] + on * emy[ c ];
    }

    // An edge that conducts, from cell c to the cell o further on: the two currents, and the field with them. `curl`: the curl of H there, A/m2.
    // THE GUARD (mine): the charges are stepped explicitly, and a cell beside one with far more carriers passes L / (its own) of its content a step,
    // L the logarithmic mean: at a metal's contact, where the density falls by tens to the cell, that is more than it holds, and the step rings and
    // goes negative (measured: his constants at his full step do, at a high-W metal on P+). So an edge's whole current of a gas, diffusion and
    // drift alike, is scaled down until it passes at most STEEP of the smaller cell's content a step. Nothing flows at rest either way (the two
    // parts still cancel), charge is still kept, and an edge that is not steep is not touched.
    inline void edge( int c, int o, double curl, double* E, double* Jn, double* Jp, double eps, double dn, double dp, double kn, double kp ) {
        const double prev = E[ c ], mf = std::min( mob[ c + o ], mob[ c ] );
        const double n1 = -rho_n[ c ], n2 = -rho_n[ c + o ], p1 = rho_p[ c ], p2 = rho_p[ c + o ];
        const double ln = logmean( n2, n1 ), lp = logmean( p2, p1 ), nl = std::min( n1, n2 ), pl = std::min( p1, p2 );
        const double mn = ln > 0 && kn * ln > STEEP * nl ? mf * STEEP * nl / ( kn * ln ) : mf, mp = lp > 0 && kp * lp > STEEP * pl ? mf * STEEP * pl / ( kp * lp ) : mf;
        const double sn = mn * MU_ELECTRON * ln, sp = mp * MU_HOLE * lp;
        const double jn = mn * D_ELECTRON * ( n2 - n1 ) / DS + sn * dn, jp = -mp * D_HOLE * ( p2 - p1 ) / DS + sp * dp;
        const double half = 0.5 * dt * ( sn + sp ) / eps;
        const double now = ( prev * ( 1 - half ) + ( curl - jn - jp ) * dt / eps ) / ( 1 + half );
        E[ c ] = now, Jn[ c ] = jn + 0.5 * sn * ( prev + now ), Jp[ c ] = jp + 0.5 * sp * ( prev + now );
    }
    // One step. For a small cache it touches as little as it can: the carriers' cells first (their charges from the currents of the step before:
    // nothing there asks for H), then ONE sweep down the grid that does a row of Hz and, right behind it, that row of Ex and Ey (three arrays, and
    // coefficients only where a run is not empty space), then the conducting edges from their lists. The absorbing layer's charge and current are
    // not stepped at all: where nothing else holds charge, Gauss's law says what they are (charge( ), sync( )).
    void step( ) {
        const int n = N;
        const double k = dt / DS;
        const bool rest_ = resting > 0 && dt > 0;
        for ( int c : carriers ) {  // the charges, from the currents of the step before
            const double quick = rest_ ? 0.05 * E_CHARGE / ( dt * ( rho_p[ c ] - rho_n[ c ] ) + 1e-300 ) : R[ c ];
            const double gen = quick * ( K[ c ] + rho_n[ c ] * rho_p[ c ] / ( E_CHARGE * E_CHARGE ) );
            rho_n[ c ] += -( Jx_n[ c ] - Jx_n[ c - 1 ] + Jy_n[ c ] - Jy_n[ c - n ] ) * k + dt * Q_N * gen;
            rho_p[ c ] += -( Jx_p[ c ] - Jx_p[ c - 1 ] + Jy_p[ c ] - Jy_p[ c - n ] ) * k + dt * Q_P * gen;
            const double e2 = 0.5 * ( Ex[ c ] * Ex[ c ] + Ex[ c - 1 ] * Ex[ c - 1 ] + Ey[ c ] * Ey[ c ] + Ey[ c - n ] * Ey[ c - n ] );
            mob[ c ] = e2 > E_SAT * E_SAT ? E_SAT / sqrt( e2 ) : 1;
        }
        double *h = Hz.data( ), *ex = Ex.data( ), *ey = Ey.data( ), *cur = rowA.data( ) + 1, *above = rowB.data( ) + 1;
        const double b0 = dt / ( EPS0 * DS ), hB0 = dt / ( DS * MU0 ), hC0 = HZ_DISSIPATION * dt / ( DS * DS );
        const double *a_ = hA.data( ), *b_ = hB.data( ), *c_ = hC.data( ), *ax = aAx.data( ), *bx = aBx.data( ), *ay = aAy.data( ), *by = aBy.data( );
        std::fill( rowA.begin( ), rowA.end( ), 0.0 ), std::fill( rowB.begin( ), rowB.end( ), 0.0 );
        for ( int j = 0; j < n - 1; j++ ) {
            const int r = j * n;
            memcpy( cur, h + r, size_t( n ) * sizeof( double ) );  // this row of Hz as it was; `above` is the row before as it was
            for ( int q = rowH[ size_t( j ) ]; q < rowH[ size_t( j + 1 ) ]; q++ ) {
                const Run u = runsH[ size_t( q ) ];
                if ( u.kind == 0 )
                    for ( int c = u.from; c < u.to; c++ )
                        h[ c ] = cur[ c - r ] + hB0 * ( ey[ c ] - ey[ c + 1 ] + ex[ c + n ] - ex[ c ] ) + hC0 * ( cur[ c - r + 1 ] + h[ c + n ] + cur[ c - r - 1 ] + above[ c - r ] - 4 * cur[ c - r ] );
                else
                    for ( int c = u.from; c < u.to; c++ )
                        h[ c ] = a_[ c ] * cur[ c - r ] + b_[ c ] * ( ey[ c ] - ey[ c + 1 ] + ex[ c + n ] - ex[ c ] ) + c_[ c ] * ( cur[ c - r + 1 ] + h[ c + n ] + cur[ c - r - 1 ] + above[ c - r ] - 4 * cur[ c - r ] );
            }
            std::swap( cur, above );
            for ( int q = rowX[ size_t( j ) ]; q < rowX[ size_t( j + 1 ) ]; q++ ) {
                const Run u = runsX[ size_t( q ) ];
                if ( u.kind == 0 )
                    for ( int c = u.from; c < u.to; c++ )
                        ex[ c ] += b0 * ( h[ c ] - h[ c - n ] );
                else if ( u.kind == 1 )
                    for ( int c = u.from; c < u.to; c++ )
                        ex[ c ] = ax[ c ] * ex[ c ] + bx[ c ] * ( h[ c ] - h[ c - n ] );
            }
            for ( int q = rowY[ size_t( j ) ]; q < rowY[ size_t( j + 1 ) ]; q++ ) {
                const Run u = runsY[ size_t( q ) ];
                if ( u.kind == 0 )
                    for ( int c = u.from; c < u.to; c++ )
                        ey[ c ] -= b0 * ( h[ c ] - h[ c - 1 ] );
                else if ( u.kind == 1 )
                    for ( int c = u.from; c < u.to; c++ )
                        ey[ c ] = ay[ c ] * ey[ c ] - by[ c ] * ( h[ c ] - h[ c - 1 ] );
            }
        }
        const double kn = D_ELECTRON * dt / ( DS * DS ), kp = D_HOLE * dt / ( DS * DS );
        for ( int c : condX )
            edge( c, 1, ( h[ c ] - h[ c - n ] ) / DS, ex, Jx_n.data( ), Jx_p.data( ), epsx[ c ], fnx[ c ], fpx[ c ], kn, kp );
        for ( int c : condY )
            edge( c, n, -( h[ c ] - h[ c - 1 ] ) / DS, ey, Jy_n.data( ), Jy_p.data( ), epsy[ c ], fny[ c ], fpy[ c ], kn, kp );
        if ( rest_ ) {
            if ( --resting == 0 )
                drive( );  // (at rest: the sources come on)
        } else {
            time += dt;
        }
        if ( ++steps % GAUSS_EVERY == 0 )
            gauss( );
    }
    // COMING TO REST (mine, not his: his examples are files that hold a world already at rest, and these are built by code). A junction that has
    // just been painted is neutral cell by cell, and by his rates it takes a hundred thousand steps to shed the carriers that spill across it. At
    // rest n p = K everywhere whatever the rate of recombination is, so for `count` steps the rate is made as fast as is stable (a twentieth of the
    // way to n p = K each step) and the sources are held off: the same rest, a hundred times sooner. Time does not run meanwhile.
    void rest( int count ) { resting = count, drive( ); }
    void run( int count ) {
        for ( int s = 0; s < count; s++ )
            step( );
    }

    // A cell of the absorbing layer that holds no carriers: its charge is not stepped, it is what Gauss's law makes of the field there.
    bool lossy( int c ) const { return cond[ size_t( c ) ] == 0 && mat[ size_t( c ) ].absorptivity > 0; }
    double charge( int c ) const { return lossy( c ) ? divergence( c ) : rho_abs[ size_t( c ) ] + rho_n[ size_t( c ) ] + rho_p[ size_t( c ) ] + rho_back[ size_t( c ) ]; }  // a cell's (not on the box), C/m3
    // The charge a cell will hold once the currents that are stored have been taken into it: what the field already answers to.
    double pending( int c ) const {
        return lossy( c ) ? divergence( c ) : charge( c ) - ( Jx_n[ c ] - Jx_n[ c - 1 ] + Jy_n[ c ] - Jy_n[ c - N ] + Jx_p[ c ] - Jx_p[ c - 1 ] + Jy_p[ c ] - Jy_p[ c - N ] ) * dt / DS;
    }
    void sync( ) {  // the arrays a step does not keep up, made what a file says of them: the layer's charge and current, every cell's whole charge
        for ( int j = 1; j < N - 1; j++ )
            for ( int c = j * N + 1, end = j * N + N - 1; c < end; c++ ) {
                if ( lossy( c ) )
                    rho_abs[ size_t( c ) ] = divergence( c );
                rho_free[ size_t( c ) ] = charge( c );
            }
        for ( size_t c = 0; c < Ex.size( ); c++ )
            Jx_abs[ c ] = sAx[ c ] * Ex[ c ], Jy_abs[ c ] = sAy[ c ] * Ey[ c ];
    }
    double divergence( int c ) const { return ( Ex[ c ] * epsx[ c ] - Ex[ c - 1 ] * epsx[ c - 1 ] + Ey[ c ] * epsy[ c ] - Ey[ c - N ] * epsy[ c - N ] ) / DS; }  // of eps E, at a cell: C/m3
    // How far field and charge are from each other: the worst cell's div( eps E ) - rho, and (*of) the largest charge or flux there is to hold it against.
    double mismatch( double* of = nullptr ) const {
        double worst = 0, most = 1e-300;
        for ( int j = 1; j < N - 1; j++ )
            for ( int c = j * N + 1, end = j * N + N - 1; c < end; c++ ) {
                double d = divergence( c ), r = pending( c );
                worst = std::max( worst, fabs( d - r ) ), most = std::max( most, std::max( fabs( r ), ( fabs( Ex[ c ] * epsx[ c ] ) + fabs( Ey[ c ] * epsy[ c ] ) ) / DS ) );
            }
        if ( of )
            *of = most;
        return worst;
    }
    // Field and charge put to each other: E takes the gradient of the potential that carries the difference. -> turns of the sum (0: nothing to do)
    int gauss( double fine = 1e-10 ) {
        double of;
        gaussTurns = 0;
        if ( mismatch( &of ) <= fine * of )
            return 0;
        std::vector<double>& b = scratch;
        std::vector<double> psi( b.size( ), 0 );
        for ( int j = 1; j < N - 1; j++ )
            for ( int c = j * N + 1, end = j * N + N - 1; c < end; c++ )
                b[ size_t( c ) ] = DS * DS * ( divergence( c ) - pending( c ) ) / EPS0;
        gaussTurns = sum.solve( b.data( ), psi.data( ), 0.1 * fine * of * DS * DS / EPS0, 200 );
        for ( int j = 0; j < N; j++ )
            for ( int i = 0; i < N; i++ ) {
                int c = j * N + i;
                if ( i < N - 1 )
                    Ex[ size_t( c ) ] += ( psi[ size_t( c + 1 ) ] - psi[ size_t( c ) ] ) / DS;
                if ( j < N - 1 )
                    Ey[ size_t( c ) ] += ( psi[ size_t( c + N ) ] - psi[ size_t( c ) ] ) / DS;
            }
        return gaussTurns;
    }
    // The potential whose gradient is the field (its curl-free part), 0 on the box: from the field's divergence, as his is (his multigridSolve with
    // computePhi, desktop 1.4: not from the charges, so it shows what the field is, also in the hundred steps before field and charge are next put
    // to each other). `most` turns from where it last stood (two a frame keep up with a world that runs; a hundred are the answer to the last
    // figure). Then the probes read. -> the turns taken
    int potential( int most = 100, double fine = 1e-9 ) {
        std::vector<double>& b = scratch;
        double big = 1e-300;
        for ( int j = 1; j < N - 1; j++ )
            for ( int c = j * N + 1, end = j * N + N - 1; c < end; c++ )
                b[ size_t( c ) ] = DS * DS * divergence( c ) / EPS0, big = std::max( big, fabs( b[ size_t( c ) ] ) );
        int turns = sum.solve( b.data( ), phi.data( ), fine * big, most );
        read( );
        return turns;
    }
    double volts( int i, int j ) const { return phi[ size_t( at( i, j ) ) ] - ( grounded ? phi[ size_t( at( ground.x, ground.y ) ) ] : 0 ); }
    // The current across the way from cell 1 to cell 2 (along the cells' sides, across first and then down), from its right to its left, in amperes for DEPTH.
    double current( int x1, int y1, int x2, int y2 ) const {
        double sum_ = 0;
        auto jx = [ & ]( int i, int j ) { size_t c = size_t( at( i, j ) ); return Jx_n[ c ] + Jx_p[ c ]; };
        auto jy = [ & ]( int i, int j ) { size_t c = size_t( at( i, j ) ); return Jy_n[ c ] + Jy_p[ c ]; };
        int i = x1, j = y1;  // the corner at the top left of cell (i, j)
        for ( ; i < x2; i++ )
            sum_ += j >= 1 ? jy( i, j - 1 ) : 0;
        for ( ; i > x2; i-- )
            sum_ -= j >= 1 ? jy( i - 1, j - 1 ) : 0;
        for ( ; j < y2; j++ )
            sum_ -= i >= 1 ? jx( i - 1, j ) : 0;
        for ( ; j > y2; j-- )
            sum_ += i >= 1 ? jx( i - 1, j - 1 ) : 0;
        return -sum_ * DS * DEPTH;
    }
    // HIS voltmeter (calcMiscFields: F): at a cell that conducts, the electrochemical potential of its carriers as a voltage, the electrons' and the
    // holes' weighed by how well each conducts there, less his 4.7 V (silicon's work function) so that silicon at rest in no field reads 0. It is level
    // wherever nothing flows, across a junction too, which the electric potential is not. Not a number where nothing conducts (his page prints "NaN V").
    double fermiN( int c ) const { return ( F0n[ c ] + KT * log( rho_n[ c ] / Q_N ) ) / Q_N + phi[ c ] - W_SEMI / EV; }  // the electrons' alone (his view of it)
    double fermiP( int c ) const { return ( F0p[ c ] + KT * log( rho_p[ c ] / Q_P ) ) / Q_P + phi[ c ] - W_SEMI / EV; }  // the holes'
    double fermi( int c ) const {
        if ( cond[ c ] == 0 )
            return NAN;
        const double sn = MU_ELECTRON * -rho_n[ c ], sp = MU_HOLE * rho_p[ c ];
        return !( sn > 0 ) ? fermiP( c ) : !( sp > 0 ) ? fermiN( c ) : ( sn * fermiN( c ) + sp * fermiP( c ) ) / ( sn + sp );  // (his has no such guard: a gas that is not there makes his 0 x infinity)
    }
    // HIS ammeter (calcCurrent, accumCurrent): his walk along the line from cell 0 to cell 1, a cell at a time along its longer way, adding the SIZE of the
    // current through each side it crosses (both sides of a corner cut diagonally). In amperes for a metre of depth: his page shows it times DEPTH.
    double crossing( int x0, int y0, int x1, int y1 ) const {
        auto jx = [ & ]( int i, int j ) { size_t c = size_t( at( i, j ) ); return i < 0 || j < 0 || i >= N || j >= N ? 0 : fabs( Jx_n[ c ] + Jx_p[ c ] + sAx[ c ] * Ex[ c ] ); };
        auto jy = [ & ]( int i, int j ) { size_t c = size_t( at( i, j ) ); return i < 0 || j < 0 || i >= N || j >= N ? 0 : fabs( Jy_n[ c ] + Jy_p[ c ] + sAy[ c ] * Ey[ c ] ); };
        auto accum = [ & ]( int a, int b, int c, int d ) {
            const int dx = c - a, dy = d - b;
            return dx == 1 && dy == 0 ? jy( a + 1, b ) : dx == -1 && dy == 0 ? jy( a, b ) : dx == 0 && dy == 1 ? jx( a, b + 1 ) : dx == 0 && dy == -1 ? jx( a, b )
                 : dx == 1 && dy == 1 ? jx( a, b + 1 ) + jy( a + 1, b + 1 ) : dx == 1 && dy == -1 ? jx( a, b ) + jy( a + 1, b - 1 )
                 : dx == -1 && dy == 1 ? jx( a, b + 1 ) + jy( a, b + 1 ) : dx == -1 && dy == -1 ? jx( a, b ) + jy( a, b - 1 ) : 0.0;
        };
        double dy = y1 - y0, dx = x1 - x0, t = 0.5, J = 0;
        if ( fabs( dx ) > fabs( dy ) ) {
            const double m = dy / dx;
            const int step_ = dx < 0 ? -1 : 1;
            for ( t += y0; x0 != x1; ) {
                const int was = x0;
                const double tWas = t;
                x0 += step_, t += m * step_;
                J += accum( was, int( floor( tWas ) ), x0, int( floor( t ) ) );
            }
        } else {
            const double m = dy == 0 ? 0 : dx / dy;
            const int step_ = dy < 0 ? -1 : 1;
            for ( t += x0; y0 != y1; ) {
                const int was = y0;
                const double tWas = t;
                y0 += step_, t += m * step_;
                J += accum( int( floor( tWas ) ), was, int( floor( t ) ), y0 );
            }
        }
        return J * DS;
    }
    double level( int i, int j ) const { return i < 0 || j < 0 || i >= N || j >= N ? NAN : fermi( at( i, j ) ); }
    void read( ) {
        for ( Probe& p : probes )
            p.potential = volts( p.x, p.y ), p.level = level( p.x, p.y );
        for ( Clamp& c : clamps )
            c.current = current( c.x1, c.y1, c.x2, c.y2 ), c.flow = crossing( c.x1, c.y1, c.x2, c.y2 );
        ground.potential = 0, ground.level = grounded ? level( ground.x, ground.y ) : 0;
    }
    // What a voltage probe shows, his way: its level, against the ground's if there is a ground. Not a number: one of the two is on nothing that conducts.
    double shown( const Probe& p ) const { return grounded ? p.level - ground.level : p.level; }
    double shown( const Clamp& c ) const { return c.flow * DEPTH; }  // amperes, for his depth of 1 mm

    // ---- what is read off a cell ----
    void fieldAt( int c, double& ex, double& ey ) const { ex = 0.5 * ( Ex[ c ] + Ex[ c - 1 ] ), ey = 0.5 * ( Ey[ c ] + Ey[ c - N ] ); }
    double hAt( int c ) const { return 0.25 * ( Hz[ c ] + Hz[ c - 1 ] + Hz[ c - N ] + Hz[ c - N - 1 ] ); }
    // One of his scalar views at a cell (not on the box), as his render() and calcMiscFields() work it out. -> false: there is nothing to read there (no
    // carriers for a carrier's potential). S_COMBINED: v is the holes' charge and *second the electrons' (his picture of it is a logarithm of each).
    double generation( int c ) const { return cond[ c ] != 0 ? R[ c ] * ( K[ c ] + rho_n[ c ] * rho_p[ c ] / ( E_CHARGE * E_CHARGE ) ) : 0; }  // his G: pairs made a second and cubic metre (under 0: lost)
    bool scalar( int view_, int i, int j, double& v, double* second = nullptr ) const {
        v = 0;
        if ( i < 1 || j < 1 || i >= N - 1 || j >= N - 1 || view_ <= S_NONE || view_ >= SCALARS )
            return false;
        const int c = at( i, j );
        auto mid = [ & ]( const std::vector<double>& x, const std::vector<double>& y, double& a, double& b ) { a = 0.5 * ( x[ c ] + x[ c - 1 ] ), b = 0.5 * ( y[ c ] + y[ c - N ] ); };  // a cell's, of what lives on its edges
        double a, b, a2, b2;  // (each view reads only the arrays it shows: a picture is 16 thousand of these)
        switch ( view_ ) {
        case S_E: mid( Ex, Ey, a, b ), v = sqrt( a * a + b * b ); break;
        case S_B: v = MU0 * mat[ size_t( c ) ].mu_r * hAt( c ); break;
        case S_CHARGE: v = charge( c ); break;
        case S_CURRENT: mid( Jx_n, Jy_n, a, b ), mid( Jx_p, Jy_p, a2, b2 ), v = sqrt( ( a + a2 ) * ( a + a2 ) + ( b + b2 ) * ( b + b2 ) ); break;
        case S_H: v = hAt( c ); break;
        case S_POTENTIAL: v = phi[ size_t( c ) ]; break;  // (his: against the box, not against the ground)
        case S_ENERGY: mid( Ex, Ey, a, b ), v = 0.5 * EPS0 * mat[ size_t( c ) ].eps_r * ( a * a + b * b ) + 0.5 * MU0 * mat[ size_t( c ) ].mu_r * hAt( c ) * hAt( c ); break;
        case S_ELECTRONS: v = rho_n[ c ]; break;
        case S_HOLES: v = rho_p[ c ]; break;
        case S_COMBINED:
            v = rho_p[ c ];
            if ( second )
                *second = rho_n[ c ];
            break;
        case S_BACKGROUND: v = rho_back[ c ]; break;
        case S_RECOMBINATION: v = -generation( c ); break;
        case S_LIGHT: v = mat[ size_t( c ) ].semiconducting ? std::max( 0.0, -generation( c ) ) : 0; break;  // (pairs that meet in a semiconductor: each gives up a photon)
        case S_ELECTRON_POT:
        case S_HOLE_POT:
        case S_AVERAGE_POT:
            if ( cond[ c ] == 0 )
                return false;
            v = view_ == S_ELECTRON_POT ? fermiN( c ) : view_ == S_HOLE_POT ? fermiP( c ) : fermi( c );
            break;
        case S_HEAT:     // his Q: what the carriers give the lattice, W/m3: the field's work on the current, each gas's fall through its own energy E0 (the
        case S_ENTROPY:  // Peltier heat at a junction: it can be under 0, a junction that cools), and the pairs' energy where they meet. His S is the same sum
        {                // with the whole free energy F (E0 less the entropy's part, k T ln n and all) in the place of E0: the free energy lost, never under 0 at rest.
            const bool free_ = view_ == S_ENTROPY;
            auto en = [ & ]( int q ) { return free_ ? F0n[ q ] + KT * log( rho_n[ q ] / Q_N ) : E0n[ q ]; };
            auto ep = [ & ]( int q ) { return free_ ? F0p[ q ] + KT * log( rho_p[ q ] / Q_P ) : E0p[ q ]; };
            auto fall = [ & ]( int q, int o, const uint8_t* k, const std::vector<double>& Jn, const std::vector<double>& Jp ) {  // across the edge from cell q to cell q + o
                return k[ q ] == 2 ? -( en( q + o ) - en( q ) ) / DS * Jn[ q ] / Q_N - ( ep( q + o ) - ep( q ) ) / DS * Jp[ q ] / Q_P : 0.0;
            };
            const double g = generation( c );
            v = ( cond[ c ] != 0 ? -g * ( en( c ) + ep( c ) ) : 0 ) + 0.5 * ( fall( c - 1, 1, kx.data( ), Jx_n, Jx_p ) + fall( c, 1, kx.data( ), Jx_n, Jx_p ) + fall( c - N, N, ky.data( ), Jy_n, Jy_p ) + fall( c, N, ky.data( ), Jy_n, Jy_p ) ) +
                0.5 * ( Ex[ c - 1 ] * ( Jx_n[ c - 1 ] + Jx_p[ c - 1 ] ) + Ex[ c ] * ( Jx_n[ c ] + Jx_p[ c ] ) + Ey[ c - N ] * ( Jy_n[ c - N ] + Jy_p[ c - N ] ) + Ey[ c ] * ( Jy_n[ c ] + Jy_p[ c ] ) );
            break;
        }
        }
        return v == v;
    }
    void vector( int view_, int i, int j, double& x, double& y ) const {
        x = y = 0;
        if ( i < 1 || j < 1 || i >= N - 1 || j >= N - 1 )
            return;
        const int c = at( i, j );
        const Material& a = mat[ size_t( c ) ];
        double ex, ey;
        fieldAt( c, ex, ey );
        const double jnx = 0.5 * ( Jx_n[ c ] + Jx_n[ c - 1 ] ), jny = 0.5 * ( Jy_n[ c ] + Jy_n[ c - N ] ), jpx = 0.5 * ( Jx_p[ c ] + Jx_p[ c - 1 ] ), jpy = 0.5 * ( Jy_p[ c ] + Jy_p[ c - N ] );
        switch ( view_ ) {
        case V_E: x = ex, y = ey; break;
        case V_D: x = EPS0 * a.eps_r * ex, y = EPS0 * a.eps_r * ey; break;
        case V_ELECTRON_CURRENT: x = jnx, y = jny; break;
        case V_HOLE_CURRENT: x = jpx, y = jpy; break;
        case V_CURRENT: x = jnx + jpx, y = jny + jpy; break;
        case V_EMF: x = a.emf * cos( a.emf_direction ) * a.activated, y = a.emf * sin( a.emf_direction ) * a.activated; break;
        case V_POYNTING: x = ey * hAt( c ), y = -ex * hAt( c ); break;
        }
    }
    bool sane( double most = 1e30 ) const {  // no number that is not one, and none absurd
        for ( auto* a : { &Ex, &Ey, &Hz, &rho_n, &rho_p, &rho_abs } )
            for ( double v : *a )
                if ( !( fabs( v ) < most ) )
                    return false;
        return true;
    }

    // ---- painting ----
    // The cells joined to (i, j) that are of its material (side by side, not corner to corner), inside the design: a source's region, a switch, what a fill fills.
    std::vector<int> region( int i, int j ) const {
        std::vector<int> out;
        if ( !inside( i, j ) )
            return out;
        const uint8_t type = m( i, j ).type;
        std::vector<uint8_t> seen( mat.size( ), 0 );
        out.push_back( at( i, j ) ), seen[ size_t( at( i, j ) ) ] = 1;
        for ( size_t k = 0; k < out.size( ); k++ ) {
            int x = out[ k ] % N, y = out[ k ] / N;
            static const int D[ 4 ][ 2 ] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
            for ( auto& d : D ) {
                int u = x + d[ 0 ], v = y + d[ 1 ];
                if ( inside( u, v ) && !seen[ size_t( at( u, v ) ) ] && m( u, v ).type == type )
                    seen[ size_t( at( u, v ) ) ] = 1, out.push_back( at( u, v ) );
            }
        }
        return out;
    }
    // The brush at a cell: `size` cells across, round or square. over: whatever is there (false: only where there is vacuum). -> cells changed
    int dab( int i, int j, int size_, bool round, const Material& to, bool over, std::vector<int>* cells = nullptr ) {
        int changed_ = 0, lo = -( ( size_ - 1 ) / 2 ), hi = size_ / 2;
        for ( int v = lo; v <= hi; v++ )
            for ( int u = lo; u <= hi; u++ ) {
                if ( round && size_ > 2 && ( 2 * u - lo - hi ) * ( 2 * u - lo - hi ) + ( 2 * v - lo - hi ) * ( 2 * v - lo - hi ) > size_ * size_ )
                    continue;
                if ( !inside( i + u, j + v ) || ( !over && m( i + u, j + v ).type != VACUUM ) )
                    continue;
                if ( put( i + u, j + v, to ) ) {
                    changed_++;
                    if ( cells )
                        cells->push_back( at( i + u, j + v ) );
                }
            }
        return changed_;
    }
    int stroke( int x0, int y0, int x1, int y1, int size_, bool round, const Material& to, bool over, std::vector<int>* cells = nullptr ) {  // every cell from one end to the other
        int dx = abs( x1 - x0 ), dy = -abs( y1 - y0 ), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy, changed_ = 0;
        for ( ;; ) {
            changed_ += dab( x0, y0, size_, round, to, over, cells );
            if ( x0 == x1 && y0 == y1 )
                return changed_;
            int e2 = 2 * err;
            if ( e2 >= dy )
                err += dy, x0 += sx;
            if ( e2 <= dx )
                err += dx, y0 += sy;
        }
    }
    int box( int x0, int y0, int x1, int y1, const Material& to ) {  // a rectangle of it, both corners in, over whatever is there
        int changed_ = 0;
        for ( int j = std::min( y0, y1 ); j <= std::max( y0, y1 ); j++ )
            for ( int i = std::min( x0, x1 ); i <= std::max( x0, x1 ); i++ )
                changed_ += put( i, j, to );
        return changed_;
    }
    int fill( int i, int j, const Material& to ) {
        if ( !inside( i, j ) || m( i, j ).type == to.type )
            return 0;
        int changed_ = 0;
        for ( int c : region( i, j ) )
            changed_ += put( c % N, c / N, to );
        return changed_;
    }
    // What is not vacuum in a rectangle moved by (dx, dy), carriers and all; what it leaves is vacuum, what it lands on is replaced.
    void move( int x0, int y0, int x1, int y1, int dx, int dy ) {
        struct Cell {
            int i, j;
            Material a;
            double n, p;
        };
        std::vector<Cell> lifted;
        for ( int j = y0; j <= y1; j++ )
            for ( int i = x0; i <= x1; i++ )
                if ( inside( i, j ) && m( i, j ).type != VACUUM ) {
                    lifted.push_back( { i + dx, j + dy, m( i, j ), rho_n[ size_t( at( i, j ) ) ], rho_p[ size_t( at( i, j ) ) ] } );
                    put( i, j, Material( ) );
                }
        for ( const Cell& c : lifted )
            if ( inside( c.i, c.j ) )
                put( c.i, c.j, c.a ), rho_n[ size_t( at( c.i, c.j ) ) ] = c.n, rho_p[ size_t( at( c.i, c.j ) ) ] = c.p;
    }
    // A switch thrown, all of it. -> 1: now closed, 0: now open, -1: no switch there
    int throwSwitch( int i, int j ) {
        if ( !inside( i, j ) || m( i, j ).type != SWITCH )
            return -1;
        int to = m( i, j ).activated ? 0 : 1;
        for ( int c : region( i, j ) ) {
            Material a = mat[ size_t( c ) ];
            a.activated = to;
            put( c % N, c / N, a );
        }
        return to;
    }
    // A source's strength, all of its region: `setting` is his slider's, -50 to 50 (MAX_EMF at 50). -> cells set
    int setSource( int i, int j, double setting ) {
        if ( !inside( i, j ) || m( i, j ).type != EMF )
            return 0;
        std::vector<int> cells = region( i, j );
        for ( int c : cells ) {
            Material a = mat[ size_t( c ) ];
            a.emf = MAX_EMF * setting / 50.0;
            put( c % N, c / N, a );
        }
        return int( cells.size( ) );
    }
    int count( int type ) const {
        int k = 0;
        for ( const Material& a : mat )
            k += a.type == type;
        return k;
    }
};

// ---- the file ----
// A .semisim of version 1: gzip of one JSON object, `version` first, then his 33 keys in his order. The grid in
// a file is always 256 x 256, a[i][j] with i across: a world of 128 is written into the middle of it (cells 64
// to 191), its own absorbing layer left out and the file's own put round the 256, and what lies in a file's
// middle can be read back at 128 (fits128( )). All fifteen of a cell's material numbers are written, since his
// loader works none of them out; nothing that is not a number is ever written as one (0 instead).
// Compression is the gzip program through a pipe: no library. The reader goes through the text once, as it
// comes out of the pipe, and holds no more of it than one cell's object (most cells repeat the one before:
// those are not read twice).
struct Json {
    FILE* f = nullptr;
    const char *p = nullptr, *end = nullptr;
    std::vector<char> buf;
    bool bad = false;
    explicit Json( FILE* file ) : f( file ), buf( 1 << 16 ) { }
    explicit Json( const std::string& s ) : p( s.data( ) ), end( s.data( ) + s.size( ) ) { }
    int peek( ) {
        if ( p == end ) {
            size_t got = f ? fread( buf.data( ), 1, buf.size( ), f ) : 0;
            if ( !got )
                return -1;
            p = buf.data( ), end = p + got;
        }
        return (unsigned char)*p;
    }
    int get( ) {
        int c = peek( );
        if ( c >= 0 )
            p++;
        return c;
    }
    int ws( ) {  // -> the next character that is not space, not taken
        int c;
        while ( ( c = peek( ) ) == ' ' || c == '\n' || c == '\t' || c == '\r' )
            p++;
        return c;
    }
    bool take( char c ) { return ws( ) == c ? ( p++, true ) : false; }
    bool need( char c ) { return take( c ) ? true : ( bad = true, false ); }
    bool word( const char* w ) {
        for ( ; *w; w++ )
            if ( get( ) != *w )
                return bad = true, false;
        return true;
    }
    std::string string( ) {
        std::string s;
        if ( !need( '"' ) )
            return s;
        for ( int c; ( c = get( ) ) != '"'; ) {
            if ( c < 0 )
                return bad = true, s;
            if ( c != '\\' ) {
                s += char( c );
                continue;
            }
            c = get( );
            if ( c == 'u' ) {
                char hex[ 5 ] = { char( get( ) ), char( get( ) ), char( get( ) ), char( get( ) ), 0 };
                long u = strtol( hex, nullptr, 16 );
                if ( u < 0x80 )
                    s += char( u );
                else if ( u < 0x800 )
                    s += char( 0xC0 | u >> 6 ), s += char( 0x80 | ( u & 63 ) );
                else
                    s += char( 0xE0 | u >> 12 ), s += char( 0x80 | ( u >> 6 & 63 ) ), s += char( 0x80 | ( u & 63 ) );
            } else {
                s += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' ? '\b' : c == 'f' ? '\f' : char( c );
            }
        }
        return s;
    }
    double number( ) {  // a number as a browser or as Java writes it (1e-7, 1.0E-7); null and false are 0, true is 1; one in quotes ("10", as a page's control gives it) is itself
        int c = ws( );
        if ( c == '"' ) {
            std::string s = string( );
            return s == "true" ? 1 : strtod( s.c_str( ), nullptr );
        }
        if ( c == '{' || c == '[' )
            return skip( ), 0;
        if ( c == 'n' )
            return word( "null" ), 0;
        if ( c == 't' )
            return word( "true" ), 1;
        if ( c == 'f' )
            return word( "false" ), 0;
        char text[ 48 ];
        int k = 0;
        while ( k < 47 && ( ( c = peek( ) ) == '-' || c == '+' || c == '.' || c == 'e' || c == 'E' || ( c >= '0' && c <= '9' ) ) )
            text[ k++ ] = char( c ), p++;
        text[ k ] = 0;
        if ( k == 1 && text[ 0 ] == '0' )
            return 0;
        char* stop;
        double v = strtod( text, &stop );
        if ( !k || *stop )
            bad = true;
        return v;
    }
    void skip( ) {  // any value, unread
        int c = ws( );
        if ( c == '"' ) {
            string( );
        } else if ( c == '{' || c == '[' ) {
            char close = c == '{' ? '}' : ']';
            p++;
            if ( !take( close ) ) {
                do {
                    if ( c == '{' )
                        string( ), need( ':' );
                    skip( );
                } while ( !bad && take( ',' ) );
                need( close );
            }
        } else {
            number( );
        }
    }
    std::string object( ) {  // an object, as its text (whatever is inside it)
        std::string s;
        if ( !need( '{' ) )
            return s;
        s += '{';
        bool quoted = false;
        for ( int c, deep = 1; ; ) {
            if ( ( c = get( ) ) < 0 )
                return bad = true, s;
            s += char( c );
            if ( c == '\\' && quoted )
                s += char( get( ) );
            else if ( c == '"' )
                quoted = !quoted;
            else if ( ( c == '{' || c == '[' ) && !quoted )
                deep++;
            else if ( ( c == '}' || c == ']' ) && !quoted && --deep == 0 )
                return s;
        }
    }
};

inline std::string shellQuoted( const std::string& s ) {
    std::string q = "'";
    for ( char c : s )
        q += c == '\'' ? std::string( "'\\''" ) : std::string( 1, c );
    return q + "'";
}
inline void writeNumber( FILE* f, double v ) {
    if ( v == 0 || v != v || fabs( v ) > 1e300 )  // (never NaN or Infinity: his page reads strict JSON)
        fputc( '0', f );
    else
        fprintf( f, "%.17g", v );
}
inline std::string materialText( const Material& a ) {
    char t[ 600 ];
    auto num = []( double v ) {
        char s[ 40 ];
        if ( v != v || fabs( v ) > 1e300 )
            v = 0;
        snprintf( s, sizeof s, v == floor( v ) && fabs( v ) < 1e15 ? "%.1f" : "%.17g", v );
        return std::string( s );
    };
    snprintf( t, sizeof t, "{\"type\":\"%s\",\"modified\":%s,\"activated\":%d,\"conducting\":%d,\"semiconducting\":%d,\"emf\":%s,\"emf_direction\":%s,\"eps_r\":%s,\"mu_r\":%s,\"rho_back\":%s,\"ni\":%s,\"W\":%s,\"Eb\":%s,\"Ea\":%s,\"absorptivity\":%s}",
              KEY[ a.type < TYPES ? a.type : VACUUM ], a.modified ? "true" : "false", a.activated, a.conducting, a.semiconducting, num( a.emf ).c_str( ), num( a.emf_direction ).c_str( ), num( a.eps_r ).c_str( ), num( a.mu_r ).c_str( ),
              num( a.rho_back ).c_str( ), num( a.ni ).c_str( ), num( a.W ).c_str( ), num( a.Eb ).c_str( ), num( a.Ea ).c_str( ), num( a.absorptivity ).c_str( ) );
    return t;
}
inline bool readMaterial( const std::string& text, Material& a ) {
    Json j( text );
    a = Material( );
    if ( !j.need( '{' ) )
        return false;
    if ( !j.take( '}' ) ) {
        do {
            std::string key = j.string( );
            j.need( ':' );
            if ( key == "type" ) {
                std::string type = j.string( );
                a.type = VACUUM;
                for ( int t = 0; t < TYPES; t++ )
                    if ( type == KEY[ t ] )
                        a.type = uint8_t( t );
            } else if ( j.ws( ) == '"' || j.ws( ) == '{' || j.ws( ) == '[' ) {
                j.skip( );
            } else {
                double v = j.number( );
                if ( key == "modified" ) a.modified = v != 0;
                else if ( key == "activated" ) a.activated = int( v );
                else if ( key == "conducting" ) a.conducting = int( v );
                else if ( key == "semiconducting" ) a.semiconducting = int( v );
                else if ( key == "emf" ) a.emf = v;
                else if ( key == "emf_direction" ) a.emf_direction = v;
                else if ( key == "eps_r" ) a.eps_r = v > 0 ? v : 1;
                else if ( key == "mu_r" ) a.mu_r = v > 0 ? v : 1;
                else if ( key == "rho_back" ) a.rho_back = v;
                else if ( key == "ni" ) a.ni = v;
                else if ( key == "W" ) a.W = v;
                else if ( key == "Eb" ) a.Eb = v;
                else if ( key == "Ea" ) a.Ea = v;
                else if ( key == "absorptivity" ) a.absorptivity = v;
            }
        } while ( !j.bad && j.take( ',' ) );
        j.need( '}' );
    }
    return !j.bad;
}

// The text of a file, written to `f`. What is carried: time, all fourteen arrays, every cell's material, the probes, the ground, the description and every gui_ key.
inline void writeText( const World& w, FILE* f ) {
    const int n = w.N, off = ( FILE_N - n ) / 2;
    auto cell = [ & ]( int i, int j, bool field = false ) {  // the world's cell that a file's cell (i, j) is, or -1: outside it, or (but for E and H) its own absorbing layer
        int x = i - off, y = j - off;
        return n == FILE_N ? j * n + i : w.inside( x, y ) || ( field && x >= 0 && y >= 0 && x < n && y < n ) ? y * n + x : -1;
    };
    fprintf( f, "{\"version\":1,\"time\":" ), writeNumber( f, w.time );
    fprintf( f, ",\"gui_paused\":%s,\"gui_tooltip\":%s,\"gui_text_bg\":%s,\"gui_view\":%d,\"gui_view_vec\":%d,\"gui_view_vec_mode\":%d,\"gui_simspeed\":%d,\"gui_simspeed_2\":%d,\"gui_brightness\":%d,\"gui_brightness_vec\":%d,\"gui_elem_colors\":%s,\"gui_bc\":%d,\"description\":\"",
             w.paused ? "true" : "false", w.tooltip ? "true" : "false", w.textBg ? "true" : "false", w.view, w.viewVec, w.vecMode, w.simspeed, w.perFrame, w.bright, w.brightVec, w.colours ? "true" : "false", w.absorbing ? 0 : 1 );
    for ( unsigned char c : w.description ) {
        if ( c == '"' || c == '\\' )
            fputc( '\\', f ), fputc( c, f );
        else if ( c == '\n' )
            fputs( "\\n", f );
        else if ( c < ' ' )
            fprintf( f, "\\u%04x", c );
        else
            fputc( c, f );
    }
    fputc( '"', f );
    const struct { const char* key; const std::vector<double>* a; } ARRAYS[] = { { "ex", &w.Ex }, { "ey", &w.Ey }, { "hz", &w.Hz }, { "rho_c", &w.rho_abs }, { "rho_n", &w.rho_n }, { "rho_p", &w.rho_p }, { "rho_back", &w.rho_back },
                                                                                { "rho_free", &w.rho_free }, { "jx_c", &w.Jx_abs }, { "jy_c", &w.Jy_abs }, { "jx_n", &w.Jx_n }, { "jy_n", &w.Jy_n }, { "jx_p", &w.Jx_p }, { "jy_p", &w.Jy_p } };
    for ( auto& one : ARRAYS ) {
        fprintf( f, ",\"%s\":[", one.key );
        for ( int i = 0; i < FILE_N; i++ ) {
            fputc( i ? ',' : '[', f );
            if ( i )
                fputc( '[', f );
            for ( int j = 0; j < FILE_N; j++ ) {
                if ( j )
                    fputc( ',', f );
                int c = cell( i, j, one.a == &w.Ex || one.a == &w.Ey || one.a == &w.Hz );
                bool inner = c >= 0 && c % n >= 1 && c % n < n - 1 && c / n >= 1 && c / n < n - 1;
                double v = c < 0 ? 0 : ( *one.a )[ size_t( c ) ];
                if ( one.a == &w.rho_abs && inner && w.lossy( c ) )  // (the absorbing layer's charge and current, and every cell's whole charge, are not stepped: they are worked out here)
                    v = w.divergence( c );
                else if ( one.a == &w.rho_free && inner )
                    v = w.charge( c );
                else if ( c >= 0 && ( one.a == &w.Jx_abs || one.a == &w.Jy_abs ) )
                    v = one.a == &w.Jx_abs ? w.sAx[ size_t( c ) ] * w.Ex[ size_t( c ) ] : w.sAy[ size_t( c ) ] * w.Ey[ size_t( c ) ];
                writeNumber( f, v );
            }
            fputc( ']', f );
        }
        fputc( ']', f );
    }
    fprintf( f, ",\"materials\":[" );
    Material last;
    std::string text = materialText( last );
    for ( int i = 0; i < FILE_N; i++ ) {
        fputc( i ? ',' : '[', f );
        if ( i )
            fputc( '[', f );
        for ( int j = 0; j < FILE_N; j++ ) {
            if ( j )
                fputc( ',', f );
            int c = cell( i, j );
            double depth = absorberDepth( FILE_N, i, j );
            const Material a = c >= 0 ? w.mat[ size_t( c ) ] : w.absorbing && depth > 0 ? absorber( depth ) : Material( );
            if ( a != last )
                last = a, text = materialText( a );
            fwrite( text.data( ), 1, text.size( ), f );
        }
        fputc( ']', f );
    }
    fprintf( f, "],\"voltageprobes\":[" );
    for ( size_t k = 0; k < w.probes.size( ); k++ )
        fprintf( f, "%s{\"x\":%d,\"y\":%d,\"potential\":", k ? "," : "", w.probes[ k ].x + off, w.probes[ k ].y + off ), writeNumber( f, w.probes[ k ].level ), fputc( '}', f );
    fprintf( f, "],\"currentprobes\":[" );
    for ( size_t k = 0; k < w.clamps.size( ); k++ )
        fprintf( f, "%s{\"x1\":%d,\"y1\":%d,\"x2\":%d,\"y2\":%d,\"current\":", k ? "," : "", w.clamps[ k ].x1 + off, w.clamps[ k ].y1 + off, w.clamps[ k ].x2 + off, w.clamps[ k ].y2 + off ), writeNumber( f, w.clamps[ k ].flow ), fputc( '}', f );
    if ( w.grounded )
        fprintf( f, "],\"ground\":{\"x\":%d,\"y\":%d,\"potential\":", w.ground.x + off, w.ground.y + off ), writeNumber( f, w.ground.level ), fprintf( f, "}}" );
    else
        fprintf( f, "],\"ground\":null}" );
}
// Written beside and then renamed over, so a file is whole or not there. -> whether it is there
inline bool save( const World& w, const std::string& path ) {
    std::string part = path + ".part";
    FILE* f = popen( ( "gzip -c > " + shellQuoted( part ) ).c_str( ), "w" );
    if ( !f )
        return false;
    writeText( w, f );
    bool ok = !ferror( f );
    ok = pclose( f ) == 0 && ok;
    if ( !ok || rename( part.c_str( ), path.c_str( ) ) != 0 )
        return remove( part.c_str( ) ), false;
    return true;
}

// A world just read, made ready as his page does it: the layer put round it if the boundary absorbs, carriers filled in where there are none, field and charge put to each other.
inline void finished( World& w ) {
    if ( w.absorbing )
        w.boundary( );  // (as his loader: the outer cells are the layer's, whatever the file had there)
    w.rebuild( 0, 0, w.N - 1, w.N - 1 );
    w.dx1 = -1, w.dx0 = 1 << 30;
    w.gauss( );
}
// The text of a file read into a world of 256, and (ready) finished. -> false: not a version 1 file, or not JSON
inline bool readText( Json& j, World& w, bool ready = true ) {
    w.absorbing = false;
    w.size( FILE_N );
    w.absorbing = true;
    bool versioned = false;
    auto grid = [ & ]( std::vector<double>* a ) {  // a[i][j], or null: rows and numbers past 256 are passed over, a null inside is 0
        if ( j.ws( ) == 'n' )
            return void( j.word( "null" ) );
        j.need( '[' );
        int i = 0;
        if ( !j.take( ']' ) ) {
            do {
                if ( j.ws( ) == 'n' ) {
                    j.word( "null" );
                } else {
                    j.need( '[' );
                    int k = 0;
                    if ( !j.take( ']' ) ) {
                        do {
                            double v = j.number( );
                            if ( a && i < FILE_N && k < FILE_N )
                                ( *a )[ size_t( k * FILE_N + i ) ] = v == v && fabs( v ) < 1e300 ? v : 0;
                            k++;
                        } while ( !j.bad && j.take( ',' ) );
                        j.need( ']' );
                    }
                }
                i++;
            } while ( !j.bad && j.take( ',' ) );
            j.need( ']' );
        }
    };
    auto fields = [ & ]( int count, int* into[], double* value ) {  // an object of whole numbers and one reading
        j.need( '{' );
        if ( !j.take( '}' ) ) {
            do {
                std::string key = j.string( );
                j.need( ':' );
                double v = j.number( );
                static const char* const NAMES[ 2 ][ 4 ] = { { "x", "y", "", "" }, { "x1", "y1", "x2", "y2" } };
                for ( int k = 0; k < count; k++ )
                    if ( key == NAMES[ count == 4 ][ k ] )
                        *into[ k ] = int( v );
                if ( key == "potential" || key == "current" )
                    *value = v;
            } while ( !j.bad && j.take( ',' ) );
            j.need( '}' );
        }
    };
    if ( !j.need( '{' ) )
        return false;
    if ( !j.take( '}' ) ) {
        do {
            std::string key = j.string( );
            j.need( ':' );
            if ( key == "version" ) {
                if ( j.number( ) != 1 )
                    return false;
                versioned = true;
            } else if ( key == "time" ) w.time = j.number( );
            else if ( key == "gui_paused" ) w.paused = j.number( ) != 0;
            else if ( key == "gui_tooltip" ) w.tooltip = j.number( ) != 0;
            else if ( key == "gui_text_bg" ) w.textBg = j.number( ) != 0;
            else if ( key == "gui_view" ) w.view = int( j.number( ) );
            else if ( key == "gui_view_vec" ) w.viewVec = int( j.number( ) );
            else if ( key == "gui_view_vec_mode" ) w.vecMode = int( j.number( ) );
            else if ( key == "gui_simspeed" ) w.simspeed = int( j.number( ) );
            else if ( key == "gui_simspeed_2" ) w.perFrame = int( j.number( ) );
            else if ( key == "gui_brightness" ) w.bright = int( j.number( ) );
            else if ( key == "gui_brightness_vec" ) w.brightVec = int( j.number( ) );
            else if ( key == "gui_elem_colors" ) w.colours = j.number( ) != 0;
            else if ( key == "gui_bc" ) w.absorbing = j.number( ) == 0;
            else if ( key == "description" ) w.description = j.string( );
            else if ( key == "ex" ) grid( &w.Ex );
            else if ( key == "ey" ) grid( &w.Ey );
            else if ( key == "hz" ) grid( &w.Hz );
            else if ( key == "rho_c" ) grid( &w.rho_abs );
            else if ( key == "rho_n" ) grid( &w.rho_n );
            else if ( key == "rho_p" ) grid( &w.rho_p );
            else if ( key == "rho_back" || key == "rho_free" ) grid( nullptr );  // (his loader works these out again; so does this one)
            else if ( key == "jx_c" ) grid( &w.Jx_abs );
            else if ( key == "jy_c" ) grid( &w.Jy_abs );
            else if ( key == "jx_n" ) grid( &w.Jx_n );
            else if ( key == "jy_n" ) grid( &w.Jy_n );
            else if ( key == "jx_p" ) grid( &w.Jx_p );
            else if ( key == "jy_p" ) grid( &w.Jy_p );
            else if ( key == "materials" ) {
                std::string last;
                Material a;
                int i = 0;
                j.need( '[' );
                if ( !j.take( ']' ) ) {
                    do {
                        j.need( '[' );
                        int k = 0;
                        if ( !j.take( ']' ) ) {
                            do {
                                if ( j.ws( ) == 'n' ) {
                                    j.word( "null" ), a = Material( ), last.clear( );
                                } else {
                                    std::string text = j.object( );
                                    if ( text != last ) {
                                        if ( !readMaterial( text, a ) )
                                            j.bad = true;
                                        last = text;
                                    }
                                }
                                if ( i < FILE_N && k < FILE_N )
                                    w.mat[ size_t( k * FILE_N + i ) ] = a;
                                k++;
                            } while ( !j.bad && j.take( ',' ) );
                            j.need( ']' );
                        }
                        i++;
                    } while ( !j.bad && j.take( ',' ) );
                    j.need( ']' );
                }
            } else if ( key == "voltageprobes" || key == "currentprobes" ) {
                j.need( '[' );
                if ( !j.take( ']' ) ) {
                    do {
                        Probe p = { 0, 0, 0 };
                        Clamp c = { 0, 0, 0, 0, 0 };
                        int* one[] = { &p.x, &p.y };
                        int* two[] = { &c.x1, &c.y1, &c.x2, &c.y2 };
                        if ( key[ 0 ] == 'v' )
                            fields( 2, one, &p.level ), w.probes.push_back( p );  // (his readings as the file has them: until the potential is next solved)
                        else
                            fields( 4, two, &c.flow ), w.clamps.push_back( c );
                    } while ( !j.bad && j.take( ',' ) );
                    j.need( ']' );
                }
            } else if ( key == "ground" ) {
                if ( j.ws( ) == 'n' ) {
                    j.word( "null" );
                } else {
                    int* one[] = { &w.ground.x, &w.ground.y };
                    fields( 2, one, &w.ground.level ), w.grounded = true;
                }
            } else {
                j.skip( );
            }
        } while ( !j.bad && j.take( ',' ) );
        j.need( '}' );
    }
    if ( j.bad || !versioned )
        return false;
    auto in = [ & ]( int x, int y ) { return x >= 0 && y >= 0 && x < FILE_N && y < FILE_N; };
    w.probes.erase( std::remove_if( w.probes.begin( ), w.probes.end( ), [ & ]( const Probe& p ) { return !in( p.x, p.y ); } ), w.probes.end( ) );
    w.clamps.erase( std::remove_if( w.clamps.begin( ), w.clamps.end( ), [ & ]( const Clamp& c ) { return !in( c.x1, c.y1 ) || !in( c.x2, c.y2 ); } ), w.clamps.end( ) );
    w.grounded = w.grounded && in( w.ground.x, w.ground.y );
    w.simspeed = w.simspeed < 0 ? 0 : w.simspeed > 20 ? 20 : w.simspeed, w.perFrame = w.perFrame < 1 ? 1 : w.perFrame > 100 ? 100 : w.perFrame;
    w.view = w.view < 0 || w.view >= SCALARS ? S_NONE : w.view, w.viewVec = w.viewVec < 0 || w.viewVec >= VECTORS ? V_NONE : w.viewVec;
    w.dt = DT_MAX * w.simspeed / 20.0;
    if ( ready )
        finished( w );
    return true;
}
// Whether all of a 256 world's design lies in the middle, where a world of 128 has room for it.
inline bool fits128( const World& w ) {
    if ( w.N != FILE_N )
        return false;
    const int off = ( FILE_N - 128 ) / 2, lo = off + BORDER, hi = off + 128 - BORDER;  // [lo, hi): what a 128 world can be painted on
    auto in = [ & ]( int x, int y ) { return x >= lo && y >= lo && x < hi && y < hi; };
    for ( int j = 0; j < FILE_N; j++ )
        for ( int i = 0; i < FILE_N; i++ )
            if ( !in( i, j ) && w.m( i, j ).type != VACUUM && w.m( i, j ).type != ABSORBER )
                return false;
    for ( const Probe& p : w.probes )
        if ( !in( p.x, p.y ) )
            return false;
    for ( const Clamp& c : w.clamps )
        if ( !in( c.x1, c.y1 ) || !in( c.x2, c.y2 ) )
            return false;
    return !w.grounded || in( w.ground.x, w.ground.y );
}
// A world of 128 made of the middle of one of 256 (which fits128( )), or one of 256 with a world of 128 in its middle. whole: `from` is a file of a
// world of 128 just read and not finished: E and H are taken for every cell of the middle, not only the design's, and the charge the absorbing layer
// held (which a file does not carry: in his page it would be charge stuck in vacuum) is, as always here, what Gauss's law makes of that field. So a world of 128
// comes back from its file as it went: nothing is put right, because nothing is out.
inline void resized( const World& from, World& to, int n, bool whole = false ) {
    const int off = ( std::max( n, from.N ) - std::min( n, from.N ) ) / 2 * ( n < from.N ? -1 : 1 );  // what is added to a place
    to.absorbing = from.absorbing, to.simspeed = from.simspeed;
    to.size( n );
    to.paused = from.paused, to.tooltip = from.tooltip, to.textBg = from.textBg, to.colours = from.colours, to.view = from.view, to.viewVec = from.viewVec, to.vecMode = from.vecMode;
    to.perFrame = from.perFrame, to.bright = from.bright, to.brightVec = from.brightVec, to.description = from.description, to.time = from.time;
    std::vector<double> World::* const FIELD[] = { &World::Ex, &World::Ey, &World::Hz }, World::* const GAS[] = { &World::rho_n, &World::rho_p, &World::Jx_n, &World::Jy_n, &World::Jx_p, &World::Jy_p };
    for ( int j = 0; j < from.N; j++ )
        for ( int i = 0; i < from.N; i++ ) {
            int x = i + off, y = j + off;
            if ( x < 0 || y < 0 || x >= n || y >= n )
                continue;
            size_t a = size_t( from.at( i, j ) ), b = size_t( to.at( x, y ) );
            bool design = from.inside( i, j ) && to.inside( x, y );
            if ( design || whole )
                for ( auto one : FIELD )
                    ( to.*one )[ b ] = ( from.*one )[ a ];
            if ( !design )
                continue;
            to.mat[ b ] = from.mat[ a ];
            for ( auto one : GAS )
                ( to.*one )[ b ] = ( from.*one )[ a ];
        }
    for ( Probe p : from.probes )
        p.x += off, p.y += off, to.probes.push_back( p );
    for ( Clamp c : from.clamps )
        c.x1 += off, c.y1 += off, c.x2 += off, c.y2 += off, to.clamps.push_back( c );
    to.grounded = from.grounded, to.ground = { from.ground.x + off, from.ground.y + off, 0, from.ground.level };
    to.rebuild( 0, 0, n - 1, n - 1 );
    to.dx1 = -1, to.dx0 = 1 << 30;
    to.gauss( );
}
// A file opened. small: at 128 if all of it fits there (else, and otherwise, at 256). -> false: no such file, or not one of his version 1
inline bool load( const std::string& path, World& w, bool small ) {
    FILE* f = popen( ( "gzip -dc " + shellQuoted( path ) + " 2>/dev/null" ).c_str( ), "r" );
    if ( !f )
        return false;
    Json j( f );
    World big( 2 );
    bool ok = readText( j, big, false );
    while ( ok && j.peek( ) >= 0 )  // (the pipe emptied, so gzip ends by itself)
        j.p = j.end;
    ok = pclose( f ) == 0 && ok;
    if ( !ok )
        return false;
    if ( small && fits128( big ) )
        resized( big, w, 128, true );
    else
        finished( big ), w = std::move( big );
    return true;
}

}  // namespace semi
