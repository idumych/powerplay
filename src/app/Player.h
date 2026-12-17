/*
 * PowerPlay — plays one audio file through the system mixer at any speed
 * from -400% to 400%, and meters it.
 *
 * A decoder thread fills a cache of decoded chunks ahead of the play head
 * (behind it when playing backwards); the sound player's thread only reads
 * the cache, so it never waits for the decoder.
 *
 * Copyright 2026 the PowerPlay authors. MIT licence.
 */
#ifndef POWERPLAY_PLAYER_H
#define POWERPLAY_PLAYER_H

// Before MediaDefs.h: VitruvianOS's media2 tests B_HOST_IS_LENDIAN without
// including it, and would make B_MEDIA_HOST_ENDIAN big-endian.
#include <ByteOrder.h>
#include <Entry.h>
#include <Locker.h>
#include <MediaDefs.h>
#include <OS.h>
#include <String.h>

#include "Equalizer.h"
#include "PlayHead.h"
#include "VUMeter.h"

class BMediaFile;
class BMediaTrack;
class BSoundPlayer;
class HttpStream;


class Player {
public:
								Player();
								~Player();

			// Opens the file, ready to play from the start (or from the
			// end, for playing backwards).
			status_t			Open(const entry_ref& ref, bool atEnd = false);
			// A remote file, through the Media Kit (V\OS)
			status_t			OpenUrl(const char* url, const char* name);
			// A live stream (radio), from FetchUrl(), taking it. It plays
			// only forwards at normal speed and can't seek; pausing or
			// stopping it lets it go (playing again reconnects).
			status_t			OpenStream(HttpStream* stream,
									const char* name, const char* url);
			// A remote file FetchUrl() fetched, deleted when closed
			status_t			OpenDownload(const char* path,
									const char* name);
			bool				IsLive() const;
			// Saves a live stream into folder, a file per song (NULL
			// stops)
			void				SetRecording(const char* folder);
			// From kMsgStreamTitle: a live stream's "now playing"
			void				SetStreamTitle(const void* stream,
									const char* title);
			void				Close();
			bool				HasFile() const { return fTrack != NULL; }
			const char*			FileName() const { return fName.String(); }
			// The file format's short name, e.g. "wave", "mp3".
			const char*			FormatName() const
									{ return fFormatName.String(); }
			const entry_ref&	Ref() const { return fRef; }

			void				Play();
			void				Pause();
			// Stops and goes back to the start.
			void				Stop();
			bool				IsPlaying() const;

			// -4 to 4; negative plays backwards.
			void				SetSpeed(double speed);
			double				Speed() const;
			// 0 to 1, as a gain.
			void				SetVolume(float volume);
			float				Volume() const;
			// -1 (left) to 1 (right)
			void				SetBalance(float balance);
			// The equalizer: on or off, preamp and bands in dB (-12..12)
			void				SetEqualizer(bool enabled, float preamp,
									const float* bands);
			float				Balance() const;

			// What the file is, for a skin's display (0 when unknown)
			int32				Channels() const;
			int32				SampleRate() const;
			int32				Bitrate() const { return fBitrate; }	// kbps

			double				Duration() const;	// seconds, 0 if unknown
			double				Position() const;	// seconds
			void				Seek(double seconds);

			// Lively (peak-following) or classic VU needles
			void				SetLivelyMeter(bool lively);

			// The needles' current deflection. While nothing is being
			// played the needles fall back to rest in real time.
			void				Levels(float& left, float& right);

			// Blocks where the decoder wasn't ready (for tests).
			int32				StarvedBlocks() const { return fStarved; }

private:
			status_t			_Open(BMediaFile* file, const char* name,
									const char* sourceName, off_t size,
									bool atEnd, bool live);
	static	void				_PlayBuffer(void* cookie, void* buffer,
									size_t size,
									const media_raw_audio_format& format);
			void				_Render(float* out, size_t frames,
									uint32 channels);
	static	status_t			_DecoderEntry(void* cookie);
			void				_DecoderLoop();
			bool				_DecodeChunk(int64 chunk, float* into);
			void				_StopDecoder();

			BMediaFile*			fFile;
			HttpStream*			fStream;	// fFile's source, if live
			BString				fDownload;	// a remote file, fetched
			BMediaTrack*		fTrack;
			BSoundPlayer*		fSoundPlayer;
			media_raw_audio_format fFormat;		// decoded
			entry_ref			fRef;
			BString				fName;
			BString				fFormatName;
			int32				fBitrate;

	mutable	BLocker				fLock;
			bool				fRunning;	// the sound player is started
			bool				fPlaying;
			bool				fEnded;
			bool				fWarnedFormat;
			bool				fLive;

			audio::ChunkCache*	fCache;
			audio::PlayHead		fHead;
			audio::Equalizer	fEqualizer;
			double				fOutputRate;

			// The decoder thread's own state
			thread_id			fDecoder;
			sem_id				fWake;
	volatile bool				fQuitDecoder;
			int64				fStreamFrame;	// next frame ReadFrames gives
			float*				fReadBuffer;	// one ReadFrames' worth
			int64				fReadCapacity;
			int64				fReadFrames;	// left in fReadBuffer
			int64				fReadOffset;

			vu::StereoMeter		fMeter;
			bigtime_t			fLastMetered;
			int32				fStarved;
};

#endif	// POWERPLAY_PLAYER_H
