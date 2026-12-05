#ifndef MIDIUTILS_H
#define MIDIUTILS_H

#ifdef _WIN32
#pragma once
#endif

struct MidiTimeCode_t
{
	MidiTimeCode_t() : bValid( false ) {}
	MidiTimeCode_t( byte r, byte h, byte m, byte s, byte f )
		: nFrameRate( r ), nHours( h ), nMinutes( m ), nSeconds( s ), nFrames( f ), bValid( true ) {}
	byte nFrameRate : 2;
	byte nHours : 6;
	byte nMinutes;
	byte nSeconds;
	byte nFrames : 7;
	bool bValid : 1;
};
const byte MFR_24 = 0x0;
const byte MFR_25 = 0x1;
const byte MFR_30_DROPFRAME = 0x2;
const byte MFR_30 = 0x3;

const char *MidiMessageName( byte status );

MidiTimeCode_t ParseTimeCode( byte *msg, int msglen );

class MidiQuarterFrameParser
{
public:
	MidiQuarterFrameParser() : m_bIncomplete( true ) {}

	MidiTimeCode_t ParseMessage( byte msg );

private:
	bool m_bForward;
	bool m_bIncomplete;
	byte m_lastIndex;

	byte m_framerate;
	byte m_data[ 4 ]; // frame, seconds, minutes, hours

	const static byte s_datamask[ 4 ];
};

#endif MIDIUTILS_H