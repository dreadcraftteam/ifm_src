
#include "cbase.h"
#include "midiutils.h"
#include <windows.h>


const char *MidiMessageName( byte status )
{
	// from the "Expanded Messages List (Status Bytes)" table of the online midi spec
	// see: http://www.midi.org/about-midi/table2.shtml

	if ( ( status & 0xf0 ) == 0xf0 )
	{
		byte msgtype = status & 0x0f;
		const char *msgname[ 16 ] =
		{
			"System Exclusive", "MIDI Time Code Qtr. Frame", "Song Position Pointer", "Song Select(Song #)",
			"Undefined (0xF4)", "Undefined/Cable select (0xF5)", "Tune request", "End of SysEx (EOX)", "Timing clock",
			"Undefined (0xF9)", "Start", "Continue", "Stop", "Undefined (0xFD)", "Active Sensing", "System Reset"
		};
		return msgname[ msgtype ];
	}

	if ( ( status & 0x80 ) == 0x80 )
	{
		byte msgtype = ( status >> 4 ) & 0x07;
		//		byte channel = status & 0x0f;
		const char *msgname[] = { "Note off", "Note on", "Polyphonic aftertouch", "Control/mode change", "Program change", "Channel aftertouch", "Pitch wheel control" };
		return msgname[ msgtype ];
	}

	return "Running status"; // this isn't really a message name, so much as a missing message type which implies it's re-using the last received message type
}

MidiTimeCode_t ParseTimeCode( byte *msg, int msglen )
{
	if ( msglen != 4 && msglen != 5 )
		return MidiTimeCode_t(); // invalid message length

	bool bExpanded = msglen == 5;

	byte framerate = bExpanded ? msg[ 4 ] : ( msg[ 0 ] >> 5 ) & 0x3;
	byte hour   = bExpanded ? msg[ 0 ] : msg[ 0 ] & 0x1f;
	byte minute = msg[ 1 ];
	byte second = msg[ 2 ];
	byte frame  = msg[ 3 ];

	return MidiTimeCode_t( framerate, hour, minute, second, frame );
}

MidiTimeCode_t MidiQuarterFrameParser::ParseMessage( byte msg )
{
	byte index = ( msg >> 4 ) & 0x7;
	byte data = msg & 0xf;

	MidiTimeCode_t timecode;

	if ( !m_bIncomplete )
	{
		bool bForwards1Frame = ( m_lastIndex + 1 ) % 8 == index;
		bool bBackwards1Frame = ( index + 1 ) % 8 == m_lastIndex;
		if ( ( m_bForward && !bForwards1Frame ) || ( !m_bForward && !bBackwards1Frame ) )
		{
			m_bIncomplete = true; // start over
#ifdef _DEBUG
			char msg[ 256 ];
			V_snprintf( msg, sizeof( msg ), "(dropped quarter frame timecode message: %s %d -> %d)\n", m_bForward ? "forwards" : "backwards", m_lastIndex, index );
			::OutputDebugString( msg );
#endif
		}
	}

	if ( m_bIncomplete )
	{
		if ( index == 0 )
		{
			m_bForward = true;
			m_bIncomplete = false;
		}
		else if ( index == 7 )
		{
			m_bForward = false;
			m_bIncomplete = false;
		}
		else
			return timecode; // invalid timecode
	}
	else
	{
		if ( m_bForward && index == 0 )
		{
			timecode = MidiTimeCode_t( m_framerate, m_data[ 3 ], m_data[ 2 ], m_data[ 1 ], m_data[ 0 ] );

			// we're actually now two frames past when we started receiving this timecode message
			timecode.nFrames += 2;

			// ripple the potential carry
			byte fps = timecode.nFrameRate == MFR_24 ? 24 : timecode.nFrameRate == MFR_25 ? 25 : 30;
			if ( timecode.nFrames >= fps )
			{
				timecode.nFrames -= fps;
				if ( ++timecode.nSeconds >= 60 )
				{
					timecode.nSeconds -= 60;
					if ( ++timecode.nMinutes >= 60 )
					{
						timecode.nMinutes -= 60;
						++timecode.nHours;
					}
				}

				if ( timecode.nFrameRate == MFR_30_DROPFRAME )
				{
					// Yes, this is really how 29.97 (30 dropframe) works
					// drop the 1st 2 frames at the start of every minute except minutes 0,10,20,30,40,50
					if ( ( timecode.nFrames == 0 || timecode.nFrames == 1 ) && timecode.nSeconds == 0 && timecode.nMinutes % 10 != 0 )
					{
						timecode.nFrames = 2;
					}
				}
			}
		}
	}

	m_lastIndex = index;

	byte nByteIndex = index >> 1;
	if ( index & 0x1 ) // high nibble
	{
		byte lobits = m_data[ nByteIndex ] & 0xf;
		byte hibits = ( data & s_datamask[ nByteIndex ] ) << 4;
		m_data[ nByteIndex ] = hibits | lobits;
		if ( index == 7 )
		{
			m_framerate = ( data >> 1 ) & 0x3;
		}
	}
	else // low nibble
	{
		byte lobits = data & 0xf;
		byte hibits = m_data[ nByteIndex ] & 0xf0;
		m_data[ nByteIndex ] = hibits | lobits;
	}

	if ( !m_bForward && index == 0 )
	{
		timecode = MidiTimeCode_t( m_framerate, m_data[ 3 ], m_data[ 2 ], m_data[ 1 ], m_data[ 0 ] );
	}

	return timecode;
}

const byte MidiQuarterFrameParser::s_datamask[ 4 ] = { 0x1f, 0x3f, 0x3f, 0x1f };
