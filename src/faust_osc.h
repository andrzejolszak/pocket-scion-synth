/* ------------------------------------------------------------
copyright: "Copyright (c) 2026 Shashank Khare, MIT License"
name: "faust_osc"
Code generated with Faust 2.95.5 (https://faust.grame.fr)
Compilation options: -lang cpp -fpga-mem-th 4 -ct 1 -cn ScionFaustOsc -es 1 -mcd 16 -mdd 1024 -mdy 33 -single -ftz 0
------------------------------------------------------------ */

#ifndef  __ScionFaustOsc_H__
#define  __ScionFaustOsc_H__

#ifndef FAUSTFLOAT
#define FAUSTFLOAT float
#endif 

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <math.h>
#ifndef FAUST_INT_WRAP
#define FAUST_INT_WRAP
inline int faust_wrap_add(int a, int b) { return int((unsigned int)a + (unsigned int)b); }
inline int faust_wrap_sub(int a, int b) { return int((unsigned int)a - (unsigned int)b); }
inline int faust_wrap_mul(int a, int b) { return int((unsigned int)a * (unsigned int)b); }
#endif


#ifndef FAUSTCLASS 
#define FAUSTCLASS ScionFaustOsc
#endif

#ifdef __APPLE__ 
#define exp10f __exp10f
#define exp10 __exp10
#endif

#if defined(_WIN32)
#define RESTRICT __restrict
#else
#define RESTRICT __restrict__
#endif

class ScionFaustOscSIG0 {
	
  private:
	
	int iVec0[2];
	int iRec0[2];
	int fSampleRate;
	
  public:
	
	int getNumInputsScionFaustOscSIG0() {
		return 0;
	}
	int getNumOutputsScionFaustOscSIG0() {
		return 1;
	}
	
	void instanceInitScionFaustOscSIG0(int sample_rate) {
		fSampleRate = sample_rate;
		for (int l0 = 0; l0 < 2; l0 = faust_wrap_add(l0, 1)) {
			iVec0[l0] = 0;
		}
		for (int l1 = 0; l1 < 2; l1 = faust_wrap_add(l1, 1)) {
			iRec0[l1] = 0;
		}
	}
	
	void fillScionFaustOscSIG0(int count, float* table) {
		for (int i1 = 0; i1 < count; i1 = faust_wrap_add(i1, 1)) {
			iVec0[0] = 1;
			iRec0[0] = (faust_wrap_add(iVec0[1], iRec0[1])) % 65536;
			table[i1] = std::sin(9.58738e-05f * static_cast<float>(iRec0[0]));
			iVec0[1] = iVec0[0];
			iRec0[1] = iRec0[0];
		}
	}

};

static ScionFaustOscSIG0* newScionFaustOscSIG0() { return (ScionFaustOscSIG0*)new ScionFaustOscSIG0(); }
static void deleteScionFaustOscSIG0(ScionFaustOscSIG0* dsp) { delete dsp; }

static float ftbl0ScionFaustOscSIG0[65536];

class ScionFaustOsc : public dsp {
	
 private:
	
	int iVec1[2];
	int fSampleRate;
	float fConst0;
	float fConst1;
	FAUSTFLOAT fHslider0;
	float fVec2[2];
	float fConst2;
	float fRec2[2];
	int iRec3[2];
	int iRec1[2];
	float fConst3;
	int iRec5[2];
	int iRec4[2];
	FAUSTFLOAT fHslider1;
	int iRec7[2];
	int iRec6[2];
	FAUSTFLOAT fHslider2;
	float fVec3[2];
	float fRec8[2];
	
 public:
	ScionFaustOsc() {
	}
	
	ScionFaustOsc(const ScionFaustOsc&) = default;
	
	virtual ~ScionFaustOsc() = default;
	
	ScionFaustOsc& operator=(const ScionFaustOsc&) = default;
	
	void metadata(Meta* m) { 
		// m->declare("basics.lib/name", "Faust Basic Element Library");
		// m->declare("basics.lib/version", "1.23.10");
		// m->declare("compile_options", "-lang cpp -fpga-mem-th 4 -ct 1 -cn ScionFaustOsc -es 1 -mcd 16 -mdd 1024 -mdy 33 -single -ftz 0");
		// m->declare("copyright", "Copyright (c) 2026 Shashank Khare, MIT License");
		// m->declare("filename", "faust_osc.dsp");
		// m->declare("maths.lib/author", "GRAME");
		// m->declare("maths.lib/copyright", "GRAME");
		// m->declare("maths.lib/license", "LicenseRef-LGPL-2.1-or-later-with-Faust-exception");
		// m->declare("maths.lib/name", "Faust Math Library");
		// m->declare("maths.lib/version", "2.9.6");
		// m->declare("name", "faust_osc");
		// m->declare("oscillators.lib/name", "Faust Oscillator Library");
		// m->declare("oscillators.lib/version", "1.9.6");
		// m->declare("platform.lib/name", "Generic Platform Library");
		// m->declare("platform.lib/version", "1.3.2");
		// m->declare("signals.lib/name", "Faust Routing Library");
		// m->declare("signals.lib/version", "1.8.3");
	}

	virtual int getNumInputs() {
		return 0;
	}
	virtual int getNumOutputs() {
		return 1;
	}
	
	static void classInit(int sample_rate) {
		ScionFaustOscSIG0* sig0 = newScionFaustOscSIG0();
		sig0->instanceInitScionFaustOscSIG0(sample_rate);
		sig0->fillScionFaustOscSIG0(65536, ftbl0ScionFaustOscSIG0);
		deleteScionFaustOscSIG0(sig0);
	}
	
	virtual void instanceConstants(int sample_rate) {
		fSampleRate = sample_rate;
		fConst0 = std::min<float>(1.92e+05f, std::max<float>(5e+01f, static_cast<float>(fSampleRate)));
		fConst1 = 1.0f / fConst0;
		fConst2 = 1.0f - 44.1f / fConst0;
		fConst3 = 2.0f / fConst0;
	}
	
	virtual void instanceResetUserInterface() {
		fHslider0 = static_cast<FAUSTFLOAT>(4.5e+03f);
		fHslider1 = static_cast<FAUSTFLOAT>(3.0f);
		fHslider2 = static_cast<FAUSTFLOAT>(0.5f);
	}
	
	virtual void instanceClear() {
		for (int l2 = 0; l2 < 2; l2 = faust_wrap_add(l2, 1)) {
			iVec1[l2] = 0;
		}
		for (int l3 = 0; l3 < 2; l3 = faust_wrap_add(l3, 1)) {
			fVec2[l3] = 0.0f;
		}
		for (int l4 = 0; l4 < 2; l4 = faust_wrap_add(l4, 1)) {
			fRec2[l4] = 0.0f;
		}
		for (int l5 = 0; l5 < 2; l5 = faust_wrap_add(l5, 1)) {
			iRec3[l5] = 0;
		}
		for (int l6 = 0; l6 < 2; l6 = faust_wrap_add(l6, 1)) {
			iRec1[l6] = 0;
		}
		for (int l7 = 0; l7 < 2; l7 = faust_wrap_add(l7, 1)) {
			iRec5[l7] = 0;
		}
		for (int l8 = 0; l8 < 2; l8 = faust_wrap_add(l8, 1)) {
			iRec4[l8] = 0;
		}
		for (int l9 = 0; l9 < 2; l9 = faust_wrap_add(l9, 1)) {
			iRec7[l9] = 0;
		}
		for (int l10 = 0; l10 < 2; l10 = faust_wrap_add(l10, 1)) {
			iRec6[l10] = 0;
		}
		for (int l11 = 0; l11 < 2; l11 = faust_wrap_add(l11, 1)) {
			fVec3[l11] = 0.0f;
		}
		for (int l12 = 0; l12 < 2; l12 = faust_wrap_add(l12, 1)) {
			fRec8[l12] = 0.0f;
		}
	}
	
	virtual void init(int sample_rate) {
		classInit(sample_rate);
		instanceInit(sample_rate);
	}
	
	virtual void instanceInit(int sample_rate) {
		instanceConstants(sample_rate);
		instanceResetUserInterface();
		instanceClear();
	}
	
	virtual ScionFaustOsc* clone() {
		return new ScionFaustOsc(*this);
	}
	
	virtual int getSampleRate() {
		return fSampleRate;
	}
	
	virtual void buildUserInterface(UI* ui_interface) {
		// ui_interface->openVerticalBox("faust_osc");
		// ui_interface->addHorizontalSlider("freq", &fHslider0, FAUSTFLOAT(4.5e+03f), FAUSTFLOAT(3e+03f), FAUSTFLOAT(6e+03f), FAUSTFLOAT(1.0f));
		// ui_interface->addHorizontalSlider("gain", &fHslider2, FAUSTFLOAT(0.5f), FAUSTFLOAT(0.0f), FAUSTFLOAT(1.0f), FAUSTFLOAT(0.01f));
		// ui_interface->addHorizontalSlider("rate", &fHslider1, FAUSTFLOAT(3.0f), FAUSTFLOAT(1.0f), FAUSTFLOAT(8.0f), FAUSTFLOAT(0.1f));
		// ui_interface->closeBox();
	}
	
	virtual void compute(int count, FAUSTFLOAT** RESTRICT inputs, FAUSTFLOAT** RESTRICT outputs) {
		FAUSTFLOAT* output0 = outputs[0];
		float fSlow0 = static_cast<float>(fHslider0);
		float fSlow1 = 1.0737418e+09f * fConst1 * static_cast<float>(fHslider1);
		float fSlow2 = std::floor(fSlow1);
		int iSlow3 = static_cast<int>(fSlow2);
		int iSlow4 = static_cast<int>(16777216.0f * (fSlow1 - fSlow2));
		float fSlow5 = static_cast<float>(fHslider2);
		for (int i0 = 0; i0 < count; i0 = faust_wrap_add(i0, 1)) {
			iVec1[0] = 1;
			int iTemp0 = faust_wrap_sub(1, iVec1[1]);
			fVec2[0] = fSlow0;
			fRec2[0] = fConst2 * (std::min<float>(3.4028235e+38f, fVec2[1] - fSlow0) + fRec2[1]);
			float fTemp1 = fSlow0 + fRec2[0];
			float fTemp2 = fConst1 * fTemp1;
			float fTemp3 = 1.0737418e+09f * (fTemp2 - std::rint(fTemp2));
			float fTemp4 = std::floor(fTemp3);
			int iTemp5 = faust_wrap_add(iRec3[1], static_cast<int>(16777216.0f * (fTemp3 - fTemp4)));
			iRec3[0] = ((iTemp0) ? 0 : iTemp5 & 16777215);
			iRec1[0] = ((iTemp0) ? 0 : (faust_wrap_add(faust_wrap_add(iRec1[1], static_cast<int>(fTemp4)), iTemp5 >> 24)) & 1073741823);
			float fTemp6 = fConst3 * fTemp1;
			float fTemp7 = 1.0737418e+09f * (fTemp6 - std::rint(fTemp6));
			float fTemp8 = std::floor(fTemp7);
			int iTemp9 = faust_wrap_add(iRec5[1], static_cast<int>(16777216.0f * (fTemp7 - fTemp8)));
			iRec5[0] = ((iTemp0) ? 0 : iTemp9 & 16777215);
			iRec4[0] = ((iTemp0) ? 0 : (faust_wrap_add(faust_wrap_add(iRec4[1], static_cast<int>(fTemp8)), iTemp9 >> 24)) & 1073741823);
			int iTemp10 = faust_wrap_add(iSlow4, iRec7[1]);
			iRec7[0] = ((iTemp0) ? 0 : iTemp10 & 16777215);
			iRec6[0] = ((iTemp0) ? 0 : (faust_wrap_add(iSlow3, faust_wrap_add(iRec6[1], iTemp10 >> 24))) & 1073741823);
			float fTemp11 = static_cast<float>(iRec6[0] >> 6);
			float fTemp12 = 5.9604645e-07f * fTemp11;
			float fTemp13 = fTemp12 - static_cast<float>(static_cast<int>(fTemp12));
			fVec3[0] = fSlow5;
			fRec8[0] = fConst2 * (std::min<float>(3.4028235e+38f, fVec3[1] - fSlow5) + fRec8[1]);
			output0[i0] = static_cast<FAUSTFLOAT>((0.9f * ftbl0ScionFaustOscSIG0[std::max<int>(0, std::min<int>(static_cast<int>(0.00390625f * static_cast<float>(iRec1[0] >> 6)), 65535))] + 0.1f * ftbl0ScionFaustOscSIG0[std::max<int>(0, std::min<int>(static_cast<int>(0.00390625f * static_cast<float>(iRec4[0] >> 6)), 65535))]) * (((5.9604645e-08f * fTemp11) < 0.4f) ? ((fTemp13 < 0.7f) ? std::sin(4.4879894f * fTemp13) : 0.0f) * std::sin(4.6813378e-07f * fTemp11) : 0.0f) * (fSlow5 + fRec8[0]));
			iVec1[1] = iVec1[0];
			fVec2[1] = fVec2[0];
			fRec2[1] = fRec2[0];
			iRec3[1] = iRec3[0];
			iRec1[1] = iRec1[0];
			iRec5[1] = iRec5[0];
			iRec4[1] = iRec4[0];
			iRec7[1] = iRec7[0];
			iRec6[1] = iRec6[0];
			fVec3[1] = fVec3[0];
			fRec8[1] = fRec8[0];
		}
	}

};

#endif
