#pragma once
#include "vendor/chess.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <wasm_simd128.h>
#include <iostream>
#include <memory>
#include <sstream>

namespace jepa {
using namespace chess;
using namespace std;
constexpr int N = 192;
static_assert((2*N)%8==0);
using Half = array<float,N>;
using Vector = array<float,2*N>;
using Hidden = array<float,64>;

struct Network {
    Half features[768], bias;
    Vector head[9];
    float output[9];
};
struct Predictor {
    Vector w[64];
    Hidden b, v[2*N];
    Vector c;
};
static_assert(sizeof(Network)==(787*N+9)*sizeof(float));
static_assert(sizeof(Predictor)==(258*N+64)*sizeof(float));

inline unique_ptr<Network> net;
inline unique_ptr<Predictor[]> pred;
inline bool flex=false;
inline int defaultHorizon=4;
inline bool structuralConcepts=false;

struct Additive {
    array<float,4> weights;
    Vector residual;
    float bias;
};
inline unique_ptr<Additive> additive;

// Summing in eight lanes maintains high SIMD throughput without globally enabling fast math.
template<size_t D>
inline float dot(const array<float,D>& x, const array<float,D>& y) {
    // WebAssembly SIMD has four lanes per vector. Retain both halves of the
    // native accumulator and the same horizontal reduction order.
    v128_t lo=wasm_f32x4_splat(0),hi=lo;
    for(size_t i=0;i<D;i+=8) {
        lo=wasm_f32x4_add(lo,wasm_f32x4_mul(wasm_v128_load(&x[i]),wasm_v128_load(&y[i])));
        hi=wasm_f32x4_add(hi,wasm_f32x4_mul(wasm_v128_load(&x[i+4]),wasm_v128_load(&y[i+4])));
    }
    auto t=wasm_f32x4_add(lo,hi);
    return (wasm_f32x4_extract_lane(t,0)+wasm_f32x4_extract_lane(t,2))
          +(wasm_f32x4_extract_lane(t,1)+wasm_f32x4_extract_lane(t,3));
}

inline float clip(float x) {return clamp(x,0.f,1.f);}

constexpr int pieceValue[]={100,320,330,500,900,0,0};
// White-oriented integer contributions in both phases. Switching phase at 14
// pieces must also update the value of the stationary king.
inline const auto pieceSquare=[] {
    array<array<array<int,64>,12>,2> table{};
    for(int phase=0;phase<2;++phase) for(int p=0;p<12;++p) for(int s=0;s<64;++s) {
        int rank=(s>>3) ^ (p>=6 ? 7 : 0);
        int center=14-abs(2*(s%8)-7)-abs(2*rank-7);
        int bonus=0;
        switch(p%6) {
            case 0: bonus=rank*rank*2+center; break;
            case 1: bonus=center*5; break;
            case 2: bonus=center*2; break;
            case 3: bonus=rank==6?20:0; break;
            case 5: bonus=phase ? center*4 : -center*3; break;
        }
        table[phase][p][s]=(pieceValue[p%6]+bonus)*(p>=6 ? -1 : 1);
    }
    return table;
}();

struct alignas(32) Acc {
    Half side[2];
    int positional[2];
    static const Half& row(int view, int p, int sq) {
        return net->features[((p + view*6)%12)*64 + (sq ^ (view*56))];
    }
    void reset(const Board& board) {
        side[0]=side[1]=net->bias;
        positional[0]=positional[1]=0;
        auto occ=board.occ();
        while(occ) {
            int sq=occ.pop(),p=board.at(Square(sq));
            for(int view=0;view<2;++view) {
                positional[view]+=pieceSquare[view][p][sq];
                auto& w=row(view,p,sq);
                for(int j=0;j<N;++j) side[view][j]+=w[j];
            }
        }
    }
    // board is the position before the move. Castling targets the rook in this library.
    void update(const Acc& parent,const Board& board,Move m) {
        int a=m.from().index(),b=m.to().index(),p=board.at(m.from()),q=p;
        int capture=board.at(m.to()),captureSq=b;
        bool castle=m.typeOf()==Move::CASTLING;
        if (m.typeOf()==Move::PROMOTION) q=p+int(m.promotionType());
        if (m.typeOf()==Move::ENPASSANT) {
            captureSq=b^8;
            capture=board.at(Square(captureSq));
        }
        for(int view=0;view<2;++view) {
            const auto& ps=pieceSquare[view];
            int next=parent.positional[view]-ps[p][a]+ps[q][castle ? a+(a<b ? 2 : -2) : b];
            if(capture!=int(Piece::NONE)) next-=ps[capture][captureSq];
            if(castle) next+=ps[capture][a+(a<b ? 1 : -1)];
            positional[view]=next;
            const auto& src=parent.side[view];
            auto& dest=side[view];
            const auto& sub=row(view,p,a);
            const auto& add=row(view,q,castle ? a+(a<b ? 2 : -2) : b);
            if (capture==int(Piece::NONE)) {
                for(int j=0;j<N;++j) dest[j]=src[j]-sub[j]+add[j];
            } else {
                const auto& take=row(view,capture,captureSq);
                if(castle) {
                    const auto& rook=row(view,capture,a+(a<b ? 1 : -1));
                    for(int j=0;j<N;++j) dest[j]=src[j]-sub[j]+add[j]-take[j]+rook[j];
                } else {
                    for(int j=0;j<N;++j) dest[j]=src[j]-sub[j]+add[j]-take[j];
                }
            }
        }
    }
    // Fuse clipping and the value dot product. Preserve the original FMA order.
    int score(int stm) const {
        float val=dot(embed(stm),net->head[0])+net->output[0];
        return int(round(clamp(val*100,-20000.f,20000.f)));
    }
    Vector embed(int stm) const {
        Vector result;
        for(int j=0;j<N;++j) {
            result[j]=clip(side[stm][j]);
            result[j+N]=clip(side[1-stm][j]);
        }
        return result;
    }
};
inline int forecastHorizon(const Board& board,const Movelist& legal) {
    if(!flex) return defaultHorizon;
    const int tactical=defaultHorizon-2;
    if(board.inCheck()) return tactical;
    int captures=0;
    for(auto m:legal) {
        if(m.typeOf()==Move::PROMOTION) return tactical;
        if(board.isCapture(m) && ++captures>=4) return tactical;
    }
    return captures==0 ? 8 : defaultHorizon;
}
inline Vector forecast(const Vector& x,int horizon) {
    const int index=!flex || horizon<defaultHorizon ? 0 : horizon==defaultHorizon ? 1 : 2;
    const auto& head=pred[index];
    Hidden h;
    for(int i=0;i<64;++i) h[i]=max(0.f,dot(head.w[i],x)+head.b[i]);
    Vector y;
    for(int i=0;i<2*N;++i) y[i]=clip(x[i]+dot(head.v[i],h)+head.c[i]);
    return y;
}
inline float readout(const Vector& x,int k) {return dot(net->head[k],x)+net->output[k];}
inline int value(const Vector& x) {return int(round(clamp(readout(x,0)*100,-20000.f,20000.f)));}
inline void reportBreakdown(ostream& out,const Vector& x,int stm) {
    const int sign=stm ? -1 : 1;
    const int total=sign*value(x);
    array<int,5> parts;
    array<float,5> errors;
    int diff=total;
    for(int k=0;k<5;++k) {
        const float raw=sign*100.f*(k==4 ? dot(additive->residual,x)+additive->bias :
            additive->weights[k]*(readout(x,1+2*k)-readout(x,2+2*k)));
        parts[k]=int(round(raw));
        errors[k]=raw-parts[k];
        diff-=parts[k];
    }
    // Give any remaining centipawns to the terms most affected by rounding.
    // Only extreme evaluations can hit the search score's Â±200-pawn cap.
    if(abs(diff)>3) {
        parts[4]+=diff;
    } else while(diff) {
        const int d=diff>0 ? 1 : -1;
        int best=0;
        for(int k=1;k<5;++k)
            if(d*errors[k]>d*errors[best]) best=k;
        parts[best]+=d;
        errors[best]-=d;
        diff-=d;
    }
    out<<",\"staticCp\":"<<total<<",\"breakdown\":[";
    for(int k=0;k<5;++k) out<<(k ? "," : "")<<parts[k];
    out<<']';
}
inline string concepts(const Vector& x,int stm) {
    ostringstream os;
    os << '[';
    for(int k=0;k<4;++k) {
        auto val=[&](int s) {
            return round(clamp(readout(x,1+2*k+(stm^s))*(k ? 100.f : 40.f),0.f,100.f)*10)/10;
        };
        if(k) os << ',';
        os << '[' << val(0) << ',' << val(1) << ']';
    }
    os << ']';
    return os.str();
}

} // namespace jepa

