#include "cps3.h"
#include <math.h>

#define CPS3_VOICES		16

#define CPS3_SND_INT_RATE		(nBurnFPS / 100)
#define CPS3_SND_RATE			(42954500 / 3 / 384)
#define CPS3_SND_BUFFER_SIZE	(CPS3_SND_RATE / CPS3_SND_INT_RATE)
#define CPS3_SND_LINEAR_SHIFT	12

// The filter that brings the voices, most of them recorded at 8 to 20 kHz, to the output's rate. Repeating their samples
// instead adds a metallic noise.
#define CPS3_SND_TAPS			16
#define CPS3_SND_PHASE_BITS		8
#define CPS3_SND_PHASES			(1 << CPS3_SND_PHASE_BITS)
// Samples a change of volume takes, and how fast a voice cut short dies away, so that neither clicks.
#define CPS3_SND_RAMP			128
#define CPS3_SND_TAIL_DECAY		0.97f

typedef struct {
	UINT16 regs[16];
	UINT32 pos;
	UINT16 frac;
	float last[CPS3_SND_TAPS * 2];	// the samples around the one playing, twice over, so that any 16 in a row are in order
	INT32 next;			// where the next goes in the first copy
	float vol[2];		// left and right, on their way to what the game has set
	float out[2];		// what it last added to each side
	UINT8 order;		// 1 if each pair of samples is stored swapped, as most are, or 0
} cps3_voice;

typedef struct {
	cps3_voice voice[CPS3_VOICES];
	UINT16 key;

	UINT8 * rombase;
	UINT32 delta;
	
	double gain[2];
	INT32 output_dir[2];

	float * mix;		// a frame's voices added up, before they are clipped
	float tail[2];		// what is left of the voices cut short
} cps3snd_chip;

static cps3snd_chip * chip;
static float cps3SndFilter[CPS3_SND_PHASES][CPS3_SND_TAPS];

// A windowed sinc (Blackman's window) for each point between two samples.
static void cps3SndMakeFilter()
{
	const double pi = 3.14159265358979323846;
	const double cutoff = 0.46;		// of the voice's own rate
	const INT32 half = CPS3_SND_TAPS / 2;

	for (INT32 p = 0; p < CPS3_SND_PHASES; p++) {
		double tap[CPS3_SND_TAPS], sum = 0;
		for (INT32 k = 0; k < CPS3_SND_TAPS; k++) {
			double x = k - (half - 1) - (double)p / CPS3_SND_PHASES;
			double window = (fabs(x) < half) ? 0.42 + 0.5 * cos(pi * x / half) + 0.08 * cos(2 * pi * x / half) : 0;
			tap[k] = window * (x == 0 ? 2 * cutoff : sin(2 * pi * cutoff * x) / (pi * x));
			sum += tap[k];
		}
		for (INT32 k = 0; k < CPS3_SND_TAPS; k++) cps3SndFilter[p][k] = (float)(tap[k] / sum);
	}
}

static void cps3SndCut(cps3_voice * vptr)
{
	for (INT32 side = 0; side < 2; side++) {
		chip->tail[side] += vptr->out[side];
		vptr->out[side] = 0;
	}
}

// Most sounds are stored with each pair of samples swapped, but Street Fighter III 3rd Strike has some that aren't, which
// hiss if they are played as the others. In the right order, samples differ as much from one pair to the next as within a
// pair; in the wrong one, several times more.
static UINT8 cps3SndOrder(UINT32 start, UINT32 end)
{
	const INT8 * base = (INT8 *)chip->rombase;
	double within = 0, swapped = 0, straight = 0;

	if (start & 1) return 1;
	if (end > start + 0x2000) end = start + 0x2000;
	for (UINT32 i = start; i + 4 <= end; i += 2) {
		INT32 a = base[i + 0] - base[i + 1];
		INT32 b = base[i + 3] - base[i + 0];
		INT32 c = base[i + 2] - base[i + 1];
		within   += a * a;
		swapped  += b * b;
		straight += c * c;
	}
	return !(swapped > within * 3 && straight > within * 0.75 && straight < within * 1.33);
}

UINT8 __fastcall cps3SndReadByte(UINT32 addr)
{
	addr &= 0x000003ff;
	bprintf(PRINT_NORMAL, _T("SND Attempt to read byte value of location %8x\n"), addr);
	return 0;
}

UINT16 __fastcall cps3SndReadWord(UINT32 addr)
{
	addr &= 0x000003ff;
	
	if (addr < 0x200)	{
		return chip->voice[addr >> 5].regs[(addr>>1) & 0xf];
	} else
	if (addr == 0x200)	{
		return chip->key;
	} else

	bprintf(PRINT_NORMAL, _T("SND Attempt to read word value of location %8x\n"), addr);
	return 0;
}

UINT32 __fastcall cps3SndReadLong(UINT32 addr)
{
	addr &= 0x000003ff;
	
	bprintf(PRINT_NORMAL, _T("SND Attempt to read long value of location %8x\n"), addr);
	return 0;
}

void __fastcall cps3SndWriteByte(UINT32 addr, UINT8 data)
{
	addr &= 0x000003ff;
	bprintf(PRINT_NORMAL, _T("SND Attempt to write byte value %2x to location %8x\n"), data, addr);
}

void __fastcall cps3SndWriteWord(UINT32 addr, UINT16 data)
{
	addr &= 0x000003ff;
	
	if (addr < 0x200) {
		chip->voice[addr >> 5].regs[(addr>>1) & 0xf] = data;
		//bprintf(PRINT_NORMAL, _T("SND Attempt to write word value %4x to Chip[%02d][%02d] %s\n"), data, addr >> 5, (addr>>2) & 7, (addr & 0x02) ? "lo" : "hi" );
	} else
	if (addr == 0x200) {
		UINT16 key = data;
		for (INT32 i = 0; i < CPS3_VOICES; i++) {
			if (!(key & (1 << i)) && (chip->key & (1 << i))) cps3SndCut(&chip->voice[i]);
			// Key off -> Key on
			if ((key & (1 << i)) && !(chip->key & (1 << i)))	{
				chip->voice[i].frac = 1 << CPS3_SND_LINEAR_SHIFT;	// the first sample is due
				chip->voice[i].pos = 0;
				memset(chip->voice[i].last, 0, sizeof(chip->voice[i].last));
				chip->voice[i].next = 0;
				chip->voice[i].vol[0] = chip->voice[i].vol[1] = -1;	// starts at its full volume
				UINT16 * regs = chip->voice[i].regs;
				chip->voice[i].order = cps3SndOrder(((regs[3] << 16) | regs[2]) - 0x400000, ((regs[11] << 16) | regs[10]) - 0x400000);
			}
		}
		chip->key = key;
	} else
		bprintf(PRINT_NORMAL, _T("SND Attempt to write word value %4x to location %8x\n"), data, addr);
	
}

void __fastcall cps3SndWriteLong(UINT32 addr, UINT32 data)
{
	//addr &= 0x000003ff;
	bprintf(PRINT_NORMAL, _T("SND Attempt to write long value %8x to location %8x\n"), data, addr);
}

INT32 cps3SndInit(UINT8 * sndrom)
{
	chip = (cps3snd_chip *)BurnMalloc( sizeof(cps3snd_chip) );
	if ( chip ) {
		memset( chip, 0, sizeof(cps3snd_chip) );
		chip->rombase = sndrom;
		chip->mix = (float *)BurnMalloc(nBurnSoundLen * 2 * sizeof(float));
		if (chip->mix == NULL && nBurnSoundLen) {
			BurnFree(chip);
			return 1;
		}
		cps3SndMakeFilter();
		
		/* 
		 * CPS-3 Sound chip clock: 42954500 / 3 / 384 = 37286.89
		 * Sound interupt 80Hz 
		 */
		
		if (nBurnSoundRate) {
			//chip->delta = 37286.9 / nBurnSoundRate;
			chip->delta = (CPS3_SND_BUFFER_SIZE << CPS3_SND_LINEAR_SHIFT) / nBurnSoundLen;
			//bprintf(0, _T("BurnSnd %08x, %d, %d\n"), chip->delta, chip->burnlen, nBurnSoundLen);
		}
		
		chip->gain[BURN_SND_CPS3SND_ROUTE_1] = 1.00;
		chip->gain[BURN_SND_CPS3SND_ROUTE_2] = 1.00;
		chip->output_dir[BURN_SND_CPS3SND_ROUTE_1] = BURN_SND_ROUTE_LEFT;
		chip->output_dir[BURN_SND_CPS3SND_ROUTE_2] = BURN_SND_ROUTE_RIGHT;
		
		return 0;
	}
	return 1;
}

void cps3SndSetRoute(INT32 nIndex, double nVolume, INT32 nRouteDir)
{
	chip->gain[nIndex] = nVolume;
	chip->output_dir[nIndex] = nRouteDir;
}

void cps3SndReset()
{
}

void cps3SndExit()
{
	if (!chip)
		return;
	BurnFree( chip->mix );
	BurnFree( chip );
}

// How much of a route goes to one side.
static float cps3SndGain(INT32 nIndex, INT32 nSide)
{
	return (chip->output_dir[nIndex] & nSide) ? (float)(chip->gain[nIndex] / 256) : 0;
}

void cps3SndUpdate()
{
	if (!pBurnSoundOut) {
		// TODO: ???
		// chip->key = 0;
		return;	
	}
	
	INT8 * base = (INT8 *)chip->rombase;
	cps3_voice *vptr = &chip->voice[0];
	memset(chip->mix, 0, nBurnSoundLen * 2 * sizeof(float));

	float gain_ll = cps3SndGain(BURN_SND_CPS3SND_ROUTE_1, BURN_SND_ROUTE_LEFT);
	float gain_lr = cps3SndGain(BURN_SND_CPS3SND_ROUTE_1, BURN_SND_ROUTE_RIGHT);
	float gain_rl = cps3SndGain(BURN_SND_CPS3SND_ROUTE_2, BURN_SND_ROUTE_LEFT);
	float gain_rr = cps3SndGain(BURN_SND_CPS3SND_ROUTE_2, BURN_SND_ROUTE_RIGHT);

	for(INT32 i=0; i<CPS3_VOICES; i++, vptr++) {
		if (chip->key & (1 << i)) {
			
			UINT32 start = ((vptr->regs[ 3] << 16) | vptr->regs[ 2]) - 0x400000;
			UINT32 end   = ((vptr->regs[11] << 16) | vptr->regs[10]) - 0x400000;
			UINT32 loop  = ((vptr->regs[ 9] << 16) | vptr->regs[ 7]) - 0x400000;
			UINT32 step  = ( vptr->regs[ 6] * chip->delta ) >> CPS3_SND_LINEAR_SHIFT;

			INT32 vol_l = (INT16)vptr->regs[15];
			INT32 vol_r = (INT16)vptr->regs[14];
			float target_l = vol_l * gain_ll + vol_r * gain_rl;
			float target_r = vol_l * gain_lr + vol_r * gain_rr;
			if (vptr->vol[0] < 0) {
				vptr->vol[0] = target_l;
				vptr->vol[1] = target_r;
			}
			float left = vptr->vol[0];
			float right = vptr->vol[1];
			float ramp_l = (target_l - left) / CPS3_SND_RAMP;
			float ramp_r = (target_r - right) / CPS3_SND_RAMP;

			UINT32 pos = vptr->pos;
			UINT32 frac = vptr->frac;
			INT32 next = vptr->next;
			float * mix = chip->mix;
			float sample = 0;
			bool ended = false;

			for (INT32 j=0; j<nBurnSoundLen; j++) {
				while (frac >= (1 << CPS3_SND_LINEAR_SHIFT)) {
					if (start + pos >= end) {
						if (vptr->regs[5]) {
							pos = loop - start;
						} else {
							ended = true;
							break;
						}
					}
					// 8bit sample store with 16bit bigend ???
					vptr->last[next] = vptr->last[next + CPS3_SND_TAPS] = base[(start + pos) ^ vptr->order];
					next = (next + 1) & (CPS3_SND_TAPS - 1);
					pos++;
					frac -= 1 << CPS3_SND_LINEAR_SHIFT;
				}
				if (ended) break;

				const float * in = vptr->last + next;
				const float * tap = cps3SndFilter[frac >> (CPS3_SND_LINEAR_SHIFT - CPS3_SND_PHASE_BITS)];
				// Four sums, as each waits for the one before it.
				float a = 0, b = 0, c = 0, d = 0;
				for (INT32 k = 0; k < CPS3_SND_TAPS; k += 4) {
					a += in[k + 0] * tap[k + 0];
					b += in[k + 1] * tap[k + 1];
					c += in[k + 2] * tap[k + 2];
					d += in[k + 3] * tap[k + 3];
				}
				sample = (a + b) + (c + d);
				frac += step;

				if (j < CPS3_SND_RAMP) {
					left += ramp_l;
					right += ramp_r;
				}
				mix[0] += sample * left;
				mix[1] += sample * right;
				mix += 2;
			}

			vptr->pos = pos;
			vptr->frac = frac;
			vptr->next = next;
			vptr->vol[0] = target_l;
			vptr->vol[1] = target_r;
			vptr->out[0] = sample * left;
			vptr->out[1] = sample * right;
			if (ended) {
				chip->key &= ~(1 << i);
				vptr->out[0] = vptr->out[1] = 0;
			}
		}
	}

	for (INT32 side = 0; side < 2; side++) {
		float tail = chip->tail[side];
		for (INT32 j = side; j < nBurnSoundLen * 2; j += 2) {
			tail *= CPS3_SND_TAIL_DECAY;
			INT32 sample = (INT32)(chip->mix[j] + tail);
			pBurnSoundOut[j] = BURN_SND_CLIP(sample);
		}
		chip->tail[side] = (fabs(tail) < 0.01) ? 0 : tail;
	}
}

INT32 cps3SndScan(INT32 nAction)
{
	if (nAction & ACB_DRIVER_DATA) {
		
		SCAN_VAR( chip->voice );
		SCAN_VAR( chip->key );
		
	}
	return 0;
}

