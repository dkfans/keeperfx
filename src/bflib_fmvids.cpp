#include "pre_inc.h"
#include "bflib_fmvids.h"
#include "bflib_video.h"
#include "kfx/renderer/RendererManager.h"
#include "bflib_inputctrl.h"
#include "bflib_keybrd.h"
#include "bflib_fileio.h"
#include "kjm_input.h"
#include "kfx/audio/AudioStream.h"
#include "kfx/audio/AudioLog.h"
#include "config_settings.h"

#ifndef KFX_NO_FFMPEG
// See: https://trac.ffmpeg.org/ticket/3626
extern "C" {
	#include <libavformat/avformat.h>
	#include <libavcodec/avcodec.h>
	#include <libavutil/imgutils.h>
	#include <libswresample/swresample.h>
    #pragma GCC diagnostic warning "-Wdeprecated-declarations"
}
#endif // KFX_NO_FFMPEG

#include <cstdio>
#include <string>
#include <memory>
#include <stdexcept>
#include <chrono>
#include <algorithm>
#include "thread.hpp"
#include <vector>
#include "post_inc.h"

#ifdef KFX_NO_FFMPEG
// Built without FFmpeg (KFX_WITH_FFMPEG=OFF, e.g. mobile builds): movies are
// skipped. Returning true lets the caller carry on as if the movie had ended.
extern "C" TbBool play_smk(const char * filename, const int flags) {
	WARNLOG("Movie playback not available in this build, skipping %s", filename);
	return true;
}
#else
namespace {

static void compute_scaled_video_rect(const AVFrame & frame, const int flags,
	const int scanline, const int nlines,
	int * out_spw, int * out_sph, int * out_dst_width, int * out_dst_height)
{
	int spw = 0;
	int sph = 0;
	int dst_width = 0;
	int dst_height = 0;

	if ((flags & SMK_FullscreenStretch) && !(flags & SMK_FullscreenFit)) {
		// Use full screen resolution and fill the whole canvas by "stretching"
		dst_width = scanline;
		dst_height = nlines;
	} else {
		// Calculate the correct output size
		int in_width = frame.width;
		int in_height = frame.height;
		float units_per_px = 0;
		// relative aspect ratio difference between the source frame and destination frame
		const float relative_ar_difference = (in_width * 1.0 / in_height * 1.0) / (scanline * 1.0 / nlines * 1.0);
		// when keeping aspect ratio, instead of stretching, this is inverted depending on if we want to crop or fit
		float comparison_ratio = 1;
		if ((flags & SMK_FullscreenStretch) && (flags & SMK_FullscreenFit)) {
			// stretch source from 320x200(16:10) to 320x240 (4:3) (i.e. vertical x 1.2) - "preserve *original* aspect ratio mode"
			if (frame.width == 320 && frame.height == 200) {
				in_height = (int)(in_height * 1.2);
			}
		}
		if ((flags & SMK_FullscreenCrop) && !(flags & SMK_FullscreenFit)) {
			// fill screen (will crop)
			comparison_ratio = relative_ar_difference;
		} else {
			// fit to full screen, preserve aspect ratio (pillar/letter boxed)
			comparison_ratio = 1.0 / relative_ar_difference;
		}
		// take either the destination width or height, depending on whether
		// the destination is wider or narrower than the source
		// (same aspect ratio is treated the same as wider),
		// and also if we want to crop or fit
		if (comparison_ratio <= 1.0) {
			units_per_px = (scanline>nlines?scanline:nlines)/((in_width>in_height?in_width:in_height)/16.0);
		} else {
			units_per_px = (scanline>nlines?nlines:scanline)/((in_width>in_height?in_height:in_width)/16.0);
		}
		if ((flags & SMK_FullscreenCrop) && (flags & SMK_FullscreenFit)) {
			// Find the highest integer scale possible
			if (flags & SMK_FullscreenStretch) {
				//4:3 stretch mode (crop off to the nearest 5x/6x scale
				if (frame.width == 320 && frame.height == 200) {
					// make sure the multiple is integer divisible by 5. Use 5x as a minimum,
					// otherwise there will be no video (resolutions smaller than 1600x1200
					// will have a cropped image from a buffer of that size).
					units_per_px = (max(5, (int)(units_per_px / 16.0 / 5.0) * 5) * 16);
				}
			}
			// scale to the nearest integer multiple of the source resolution.
			units_per_px = ((int)(units_per_px / 16.0) * 16);
		}
		// Starting point coords and width for the destination buffer (based on desired aspect ratio)
		spw = (int)((scanline - in_width * units_per_px / 16.0) / 2.0);
		sph = (int)((nlines - in_height * units_per_px / 16.0) / 2.0);
		dst_width = (int)(in_width * units_per_px / 16.0);
		dst_height = (int)(in_height * units_per_px / 16.0);
	}

	*out_spw = spw;
	*out_sph = sph;
	*out_dst_width = dst_width;
	*out_dst_height = dst_height;
}

struct movie_t {

	using clock = std::chrono::high_resolution_clock;
	using duration = clock::duration;
	using time_point = clock::time_point;
	using nanoseconds = std::chrono::nanoseconds;

	AVFormatContext * m_format_context = nullptr;
	const AVCodec * m_audio_codec = nullptr;
	const AVCodec * m_video_codec = nullptr;
	AVStream * m_audio_stream = nullptr;
	AVStream * m_video_stream = nullptr;
	AVCodecContext * m_audio_context = nullptr;
	AVCodecContext * m_video_context = nullptr;
	AVPacket * m_packet = nullptr;
	AVFrame * m_frame = nullptr;
	SwrContext * m_resampler = nullptr;
	time_point m_video_start;
	AVRational m_time_base;
	kfx::audio::AudioStreamHandle m_audio_handle = 0;
	bool m_use_wall_clock = true;
	bool m_skipped = false;
	bool m_audio_started = false;
	uint64_t m_last_consumed = 0;
	uint32_t m_last_underruns = 0;
	time_point m_last_progress;
	// Converted audio the stream ring has not accepted yet, so video decoding is not held up by a full ring.
	std::vector<uint8_t> m_pending_audio;
	size_t m_pending_offset = 0; // bytes of m_pending_audio already written
	size_t m_pending_frame_bytes = 0;

	int m_audio_index = -1;
	int m_video_index;
	int m_flags;

	int m_output_audio_channels;
	int m_output_audio_frequency;
	AVChannelLayout m_output_audio_layout;
	AVSampleFormat m_output_audio_format;

	movie_t(const char * filename, const int flags) {
		m_flags = flags;
		m_video_start = time_point();
		open_input(filename);
		find_stream_info();
		setup_audio();
		setup_video();
		make_packet();
		make_frame();
		if (m_audio_context) {
			open_audio_stream();
		}
		if (m_audio_context) {
			try {
				make_resampler();
			} catch (const std::exception &) {
				kfx::audio::audio_stream_close(m_audio_handle);
				m_audio_handle = 0;
				avcodec_free_context(&m_audio_context);
				m_audio_index = -1;
				m_use_wall_clock = true;
				AUDIOWARN("Cannot convert movie audio, playing without sound");
			}
		}
		m_time_base = m_format_context->streams[m_video_index]->time_base;
	}

	~movie_t() noexcept {
		if (m_format_context) {
			avformat_close_input(&m_format_context);
		}
		if (m_audio_context) {
			avcodec_free_context(&m_audio_context);
		}
		if (m_video_context) {
			avcodec_free_context(&m_video_context);
		}
		if (m_frame) {
			av_frame_free(&m_frame);
		}
		if (m_packet) {
			av_packet_free(&m_packet);
		}
		if (m_resampler) {
			swr_free(&m_resampler);
		}
		if (m_audio_handle != 0) {
			kfx::audio::audio_stream_close(m_audio_handle);
			m_audio_handle = 0;
		}
	}

	void open_input(const char * filename) {
		if (avformat_open_input(&m_format_context, filename, nullptr, nullptr) != 0) {
			throw std::runtime_error("Cannot open source file");
		}
	}

	void open_audio_stream() {
		const kfx::audio::AudioStreamFormat format{
			kfx::audio::audio_stream_output_rate(), 2, kfx::audio::AudioSampleType::Float32};
		m_audio_handle = kfx::audio::audio_stream_open(format);
		if (m_audio_handle == 0) {
			avcodec_free_context(&m_audio_context);
			m_audio_context = nullptr;
			m_audio_index = -1;
			return;
		}
		kfx::audio::audio_stream_set_volume(m_audio_handle, std::min(1.0f, float(settings.movie_volume) / 127.0f));
		m_output_audio_channels = 2;
		m_output_audio_frequency = int(format.sample_rate);
		m_output_audio_format = AV_SAMPLE_FMT_FLT;
		m_output_audio_layout = AV_CHANNEL_LAYOUT_STEREO;
		m_use_wall_clock = false;
	}

	void find_stream_info() {
		if (avformat_find_stream_info(m_format_context, nullptr) < 0) {
			throw std::runtime_error("Could not find stream information");
		}
	}

	AVCodecContext * make_context(const AVCodec * codec) {
		const auto context = avcodec_alloc_context3(codec);
		if (!context) {
			throw std::runtime_error("Failed to allocate codec context");
		}
		return context;
	}

	const AVCodec * find_codec(const AVStream * stream) {
		return avcodec_find_decoder(stream->codecpar->codec_id);
	}

	void copy_parameters(AVCodecContext * codec_context, const AVStream * stream) {
		if (avcodec_parameters_to_context(codec_context, stream->codecpar) != 0) {
			throw std::runtime_error("Failed to copy codec parameters to decoder context");
		}
	}

	void open_codec(AVCodecContext * codec_context, const AVCodec * codec) {
		if (avcodec_open2(codec_context, codec, nullptr) != 0) {
			throw std::runtime_error("Failed to open codec");
		}
	}

	int find_best_stream(AVMediaType type) {
		return av_find_best_stream(m_format_context, type, -1, -1, nullptr, 0);
	}

	void setup_audio() {
        if (!flag_is_set(m_flags, SMK_NoSound))
        {
            m_audio_index = find_best_stream(AVMEDIA_TYPE_AUDIO);
            if (m_audio_index >= 0) {
                m_audio_stream = m_format_context->streams[m_audio_index];
                m_audio_codec = find_codec(m_audio_stream);
                if (m_audio_codec) {
                    try {
                        m_audio_context = make_context(m_audio_codec);
                        copy_parameters(m_audio_context, m_audio_stream);
                        open_codec(m_audio_context, m_audio_codec);
                    } catch (const std::exception &) {
                        avcodec_free_context(&m_audio_context);
                        m_audio_index = -1;
                        AUDIOWARN("Cannot open movie audio codec, playing without sound");
                    }
                }
            }
        }
	}

	void setup_video() {
		m_video_index = find_best_stream(AVMEDIA_TYPE_VIDEO);
		if (m_video_index < 0) {
			throw std::runtime_error("Could not find video stream");
		}
		m_video_stream = m_format_context->streams[m_video_index];
		m_video_codec = find_codec(m_video_stream);
		if (!m_video_codec) {
			throw std::runtime_error("Failed to find codec");
		}
		m_video_context = make_context(m_video_codec);
		copy_parameters(m_video_context, m_video_stream);
		open_codec(m_video_context, m_video_codec);
	}

	void make_frame() {
		m_frame = av_frame_alloc();
		if (!m_frame) {
			throw std::runtime_error("Could not allocate frame");
		}
	}

	void make_packet() {
		m_packet = av_packet_alloc();
		if (!m_packet) {
			throw std::runtime_error("Could not allocate packet");
		}
	}

	void make_resampler() {
		if (swr_alloc_set_opts2(
			&m_resampler,
			&m_output_audio_layout,
			m_output_audio_format,
			m_output_audio_frequency,
			&m_audio_context->ch_layout,
			m_audio_context->sample_fmt,
			m_audio_context->sample_rate,
			0,
			nullptr
		) != 0) {
			throw std::runtime_error("Cannot create resampler");
		}
		if (swr_init(m_resampler) != 0) {
			throw std::runtime_error("Could not initialize resampler");
		}
	}

	duration time_since_video_start() {
		if (m_video_start == time_point()) {
			m_video_start = clock::now();
			return duration();
		}
		return clock::now() - m_video_start;
	}

	void output_audio_frame() {
		if (m_audio_handle == 0) {
			return;
		}
		const auto sample_size = av_get_bytes_per_sample(m_output_audio_format);
		const auto buffer_samples = swr_get_out_samples(m_resampler, m_frame->nb_samples);
		uint8_t * buffer = nullptr;
		av_samples_alloc(
			&buffer,
			nullptr,
			m_output_audio_channels,
			buffer_samples,
			m_output_audio_format,
			1
		);
		if (!buffer) {
			return;
		}
		const int converted = swr_convert(
			m_resampler,
			&buffer,
			buffer_samples,
#if LIBSWRESAMPLE_VERSION_INT >= AV_VERSION_INT(4, 4, 100)
			// since 4.4.100, swr_convert expects a const pointer
			const_cast<const uint8_t **>(m_frame->data),
#else
			m_frame->data,
#endif
			m_frame->nb_samples
		);
		if (converted <= 0) {
			av_freep(&buffer);
			return;
		}
		const size_t frame_bytes = size_t(m_output_audio_channels) * sample_size;
		m_pending_frame_bytes = frame_bytes;
		m_pending_audio.insert(m_pending_audio.end(), buffer, buffer + size_t(converted) * frame_bytes);
		av_freep(&buffer);
		pump_audio();
		// Bound the backlog (a demuxer can deliver audio far ahead of the video); wait only past this.
		const size_t max_pending_bytes = size_t(m_output_audio_frequency) * 4 * frame_bytes;
		auto last_progress = clock::now();
		while (pending_audio_bytes() > max_pending_bytes && m_audio_handle != 0) {
			kfx::audio::audio_stream_start(m_audio_handle);
			if (pump_audio()) {
				last_progress = clock::now();
				continue;
			}
			stop_audio_if_stalled(last_progress);
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}
	}

	size_t pending_audio_bytes() const {
		return m_pending_audio.size() - m_pending_offset;
	}

	// Writes as much pending audio as the ring takes; true if any was accepted.
	bool pump_audio() {
		if (m_audio_handle == 0 || m_pending_frame_bytes == 0 || pending_audio_bytes() == 0) {
			return false;
		}
		const uint32_t frames_left = uint32_t(pending_audio_bytes() / m_pending_frame_bytes);
		const uint32_t accepted = kfx::audio::audio_stream_write(
			m_audio_handle, m_pending_audio.data() + m_pending_offset, frames_left);
		m_pending_offset += size_t(accepted) * m_pending_frame_bytes;
		if (m_pending_offset >= m_pending_audio.size()) {
			m_pending_audio.clear();
			m_pending_offset = 0;
		}
		return accepted > 0;
	}

	// Gives up on the audio clock if the ring has not moved for 2 seconds.
	void stop_audio_if_stalled(time_point last_progress) {
		if (clock::now() - last_progress > std::chrono::seconds(2)) {
			m_use_wall_clock = true;
			kfx::audio::audio_stream_close(m_audio_handle);
			m_audio_handle = 0;
			m_pending_audio.clear();
			m_pending_offset = 0;
		}
	}

	void drain_pending_audio() {
		auto last_progress = clock::now();
		while (pending_audio_bytes() > 0 && m_audio_handle != 0) {
			kfx::audio::audio_stream_start(m_audio_handle);
			if (pump_audio()) {
				last_progress = clock::now();
				continue;
			}
			stop_audio_if_stalled(last_progress);
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}
	}

	void output_video_frame() {
		// FFMpeg used to provide m_frame->palette_has_changed but it has been deprecated
		// Assume the palette has changed every frame as there is no way for us to know anymore
		LbScreenWaitVbi(); // this is a no-op today
		
		if (!RendererBeginFrame()) {
			return;
		}
		const bool scaling_mode = (m_flags & (SMK_FullscreenFit | SMK_FullscreenStretch | SMK_FullscreenCrop)) != 0;
		struct RendererPresentImageDesc present_desc = {};
		present_desc.src = m_frame->data[0];
		present_desc.src_pitch = m_frame->linesize[0];
		present_desc.src_w = m_frame->width;
		present_desc.src_h = m_frame->height;
		present_desc.palette = PRESENT_PALETTE_EMBEDDED;
		present_desc.embedded_palette = m_frame->data[1];
		if (scaling_mode) {
			compute_scaled_video_rect(*m_frame, m_flags, RendererScreenWidth(), RendererScreenHeight(),
				&present_desc.dst_x, &present_desc.dst_y, &present_desc.dst_w, &present_desc.dst_h);
		} else {
			const int dst_w = (m_flags & SMK_PixelDoubleWidth) ? 2 * m_frame->width : m_frame->width;
			const int dst_h = (m_flags & (SMK_PixelDoubleLine | SMK_InterlaceLine)) ? 2 * m_frame->height : m_frame->height;
			present_desc.dst_x = (RendererPhysicalWidth() - dst_w) >> 1;
			present_desc.dst_y = (RendererPhysicalHeight() - dst_h) >> 1;
			present_desc.dst_w = dst_w;
			present_desc.dst_h = dst_h;
		}

		RendererPresentImage(&present_desc);
		RendererEndFrame();
		RendererPresentFrame();
	}

	bool output_audio_frames() {
		while (true) {
			const auto result = avcodec_receive_frame(m_audio_context, m_frame);
			if (result != 0) {
				if (result == AVERROR(EAGAIN)) {
					return true;
				} else {
					return false;
				}
			}
			output_audio_frame();
		}
	}

	void wait_for_pts() {
		const duration pts = nanoseconds((int64_t(m_frame->pts) * (1000000000 / m_time_base.den)) * m_time_base.num);
		if (!m_use_wall_clock && m_audio_handle != 0) {
			if (!m_audio_started) {
				kfx::audio::audio_stream_start(m_audio_handle);
				m_audio_started = true;
				m_last_progress = clock::now();
				m_last_underruns = kfx::audio::audio_stream_underruns(m_audio_handle);
			}
			constexpr std::chrono::milliseconds kAudioClockLag(15);
			constexpr std::chrono::milliseconds kClockStallTimeout(500);
			const double rate = double(kfx::audio::audio_stream_output_rate());
			while (true) {
				pump_audio();
				const uint64_t consumed = kfx::audio::audio_stream_frames_consumed(m_audio_handle);
				const duration audio_time = std::chrono::duration_cast<duration>(
					std::chrono::duration<double>(double(consumed) / rate)) - kAudioClockLag;
				if (audio_time >= pts) {
					return;
				}
				if (kfx::audio::audio_stream_underruns(m_audio_handle) != m_last_underruns) {
					m_use_wall_clock = true;
					break;
				}
				if (consumed != m_last_consumed) {
					m_last_consumed = consumed;
					m_last_progress = clock::now();
				} else if (clock::now() - m_last_progress > kClockStallTimeout) {
					m_use_wall_clock = true;
					break;
				}
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
			}
		}
		if (m_video_start == time_point()) {
			m_video_start = clock::now() - pts;
		}
		const auto now = time_since_video_start();
		const auto delta = pts - now;
		if (delta > duration()) {
			std::this_thread::sleep_for(delta);
		}
	}

	bool output_video_frames() {
		while (true) {
			const auto result = avcodec_receive_frame(m_video_context, m_frame);
			if (result != 0) {
				if (result == AVERROR(EAGAIN)) {
					return true;
				} else {
					return false;
				}
			}
			wait_for_pts();
			output_video_frame();
			if (!poll_inputs()) {
				m_skipped = true;
				return false;
			} else if (m_flags & SMK_NoStopOnUserInput) {
				return true;
			} else if (lbKeyOn[KC_ESCAPE] || lbKeyOn[KC_RETURN] || lbKeyOn[KC_SPACE] || lbDisplay.LeftButton) {
				clear_key_pressed(lbInkey);
				m_skipped = true;
				return false;
			}
		}
	}

	bool decode_audio() {
		if (avcodec_send_packet(m_audio_context, m_packet) != 0) {
			return false;
		}
		return output_audio_frames();
	}

	bool decode_video() {
		if (avcodec_send_packet(m_video_context, m_packet) != 0) {
			return false;
		}
		return output_video_frames();
	}

	void flush_audio() {
		output_audio_frames();
	}

	void flush_video() {
		output_video_frames();
	}

	bool read_frame() {
		return av_read_frame(m_format_context, m_packet) >= 0;
	}

	void play() {
		while (read_frame()) {
			if (m_packet->stream_index == m_audio_index && m_audio_context) {
				if (!decode_audio()) {
					break;
				}
			} else if (m_packet->stream_index == m_video_index) {
				if (!decode_video()) {
					break;
				}
			}
		}
		if (m_audio_context) {
			flush_audio();
		}
		flush_video();
		drain_pending_audio();
		if (m_audio_handle != 0 && !m_skipped) {
			kfx::audio::audio_stream_finish(m_audio_handle);
			kfx::audio::audio_stream_start(m_audio_handle);
			const auto drain_start = clock::now();
			while (!kfx::audio::audio_stream_is_finished(m_audio_handle)
				&& clock::now() - drain_start < std::chrono::milliseconds(1500)) {
				std::this_thread::sleep_for(std::chrono::milliseconds(5));
			}
		}
	}
};

} // local

extern "C" TbBool play_smk(const char * filename, const int flags) {
	try {
		lbDisplay.LeftButton = 0; // hack?
		movie_t movie(filename, flags);
		movie.play();
		return true;
	} catch (const std::exception & e) {
		ERRORLOG("Error playing %s: %s", filename, e.what());
	}
	return false;
}
#endif // KFX_NO_FFMPEG

namespace {

enum {
	FLI_PREFIX = 0xF100,
	FLI_COLOR256 = 4,
	FLI_SS2 = 7,
	FLI_COLOR = 11,
	FLI_LC = 12,
	FLI_BLACK = 13,
	FLI_BRUN = 15,
	FLI_COPY = 16,
	FLI_PSTAMP = 18,
};

#pragma pack(1)
struct AnimFLIHeader { // sizeof=0x80
	unsigned long dsize;
	unsigned short magic;
	unsigned short frames;
	short width;
	short height;
	unsigned short depth;
	unsigned short flags;
	unsigned long speed;
	short reserved2;
	unsigned long created;
	unsigned long creator;
	unsigned long updated;
	unsigned long updater;
	short aspectx;
	short aspecty;
	char reserved3[38];
	unsigned long oframe1;
	unsigned long oframe2;
	char reserved4[40];
};
#pragma pack()

#pragma pack(1)
struct AnimFLIChunk { //sizeof=0x6
	long csize;
	unsigned short ctype;
};
#pragma pack()

#pragma pack(1)
struct AnimFLIPrefix { //sizeof=0x6
	long csize;
	unsigned short ctype;
	short nchunks;
	char reserved[8];
};
#pragma pack()

struct Animation {
	long state_flags;
	unsigned char *videobuf;
	unsigned char *chunkdata;
	unsigned char *buffer_write_pointer;
	TbFileHandle inpfhndl;
	TbFileHandle outfhndl;
	short compression_level;
	short unusedparam;
	unsigned char palette[768];
	long frame_count;
	long buffer_size;
	long unusedfield324;
	AnimFLIHeader header;
	AnimFLIChunk chunk;
	AnimFLIPrefix prefix;
	AnimFLIChunk subchunk;
	char unusedfield3C4[12];
};

Animation animation;

/**
 * Writes the data into FLI animation.
 * @return Returns false on error, true on success.
 */
short anim_write_data(void *buf, long size)
{
	return LbFileWrite(animation.outfhndl,buf,size) == size;
}

/**
 * Stores data into FLI buffer.
 * @return Returns false on error, true on success.
 */
short anim_store_data(void *buf, long size)
{
	memcpy(animation.buffer_write_pointer, buf, size);
	animation.buffer_write_pointer += size;
	return true;
}

/**
 * Reads the data from FLI animation.
 * @return Returns false on error, true on success.
 */
short anim_read_data(void *buf, long size)
{
	if (buf == NULL) {
		LbFileSeek(animation.inpfhndl,size,Lb_FILE_SEEK_CURRENT);
		return true;
	} else if (LbFileRead(animation.inpfhndl,buf,size) == size) {
		return true;
	}
	return false;
}

long anim_make_FLI_COPY(unsigned char *screenbuf)
{
	int scrpoints = animation.header.height * animation.header.width;
	memcpy(animation.buffer_write_pointer, screenbuf, scrpoints);
	animation.buffer_write_pointer += scrpoints;
	return scrpoints;
}

long anim_make_FLI_COLOUR256(unsigned char *palette)
{
	if (memcmp(animation.palette, palette, 768) == 0) {
		return 0;
	}
	unsigned short *change_count;
	unsigned char *kept_count;
	short colridx;
	short change_chunk_len;
	short kept_chunk_len;
	change_chunk_len = 0;
	kept_chunk_len = 0;
	change_count = (unsigned short *)animation.buffer_write_pointer;
	kept_count = NULL;
	animation.buffer_write_pointer += 2;
	for (colridx = 0; colridx < 256; colridx++) {
		unsigned char *anipal;
		unsigned char *srcpal;
		anipal = &animation.palette[3 * colridx];
		srcpal = &palette[3 * colridx];
		if (memcmp(anipal, srcpal, 3) == 0) {
			change_chunk_len = 0;
			kept_chunk_len++;
		} else {
			if (!change_chunk_len) {
				*animation.buffer_write_pointer = kept_chunk_len;
				kept_chunk_len = 0;
				animation.buffer_write_pointer++;
				kept_count = (unsigned char *)animation.buffer_write_pointer;
				animation.buffer_write_pointer++;
			}
			++change_chunk_len;
			*animation.buffer_write_pointer = 4 * srcpal[0];
			animation.buffer_write_pointer++;
			*animation.buffer_write_pointer = 4 * srcpal[1];
			animation.buffer_write_pointer++;
			*animation.buffer_write_pointer = 4 * srcpal[2];
			animation.buffer_write_pointer++;
			++(*kept_count);
		}
		if (change_chunk_len == 1) {
			++(*change_count);
		}
	}
	return 1;
}

/**
 * Compress data into FLI's BRUN block (8-bit Run-Length compression).
 * @return Returns unpacked size of the block which was compressed.
 */
long anim_make_FLI_BRUN(unsigned char *screenbuf) {
	unsigned char *blk_begin = animation.buffer_write_pointer;
	short w;
	short h;
	short k;
	short count;
	unsigned char *sbuf = screenbuf;
	for ( h = animation.header.height; h>0; h-- ) {
		animation.buffer_write_pointer++;
		for (w=animation.header.width; w>0; ) {
			count = 0;
			// Counting size of RLE block
			for ( k=1; w>1; k++ ) {
				if (sbuf[k] != sbuf[0]) break;
				if (count == 127) break;
				w--;
				count++;
			}
			// If RLE block would be valid
			if ( count>0 ) {
				if ( count < 127 ) {
					count++;
					w--;
				}
				*animation.buffer_write_pointer = (char)count;
				animation.buffer_write_pointer++;
				*animation.buffer_write_pointer = sbuf[0];
				animation.buffer_write_pointer++;
				sbuf += count;
			} else {
				if ( w > 1 ) {
					count=0;
					// Find the next block of at least 4 same pixels
					for ( k = 0; w>0; k++ ) {
						if ( (sbuf[k+1]==sbuf[k]) && (sbuf[k+2]==sbuf[k]) && (sbuf[k+3]==sbuf[k]) ) break;
						if ( count == -127 ) break;
						count--;
						w--;
					}
				} else {
					count=-1;
					w--;
				}
				if ( count!=0 ) {
					*animation.buffer_write_pointer = (char)count;
					animation.buffer_write_pointer++;
					memcpy(animation.buffer_write_pointer, sbuf, -count);
					sbuf -= count;
					animation.buffer_write_pointer -= count;
				}
			}
		}
	}
	// Make the block size even
	if ((size_t)animation.buffer_write_pointer & 1) {
		*animation.buffer_write_pointer='\0';
		animation.buffer_write_pointer++;
	}
	return (animation.buffer_write_pointer - blk_begin);
}

/**
 * Compress data into FLI's SS2 block.
 * @return Returns unpacked size of the block which was compressed.
 */
long anim_make_FLI_SS2(unsigned char *curdat, unsigned char *prvdat)
{
	unsigned char *blk_begin;
	blk_begin=animation.buffer_write_pointer;
	unsigned char *cbuf;
	unsigned char *pbuf;
	unsigned char *cbf;
	unsigned char *pbf;
	short h;
	short w;
	short k;
	short nsame;
	short ndiff;
	short wend;
	short wendt;
	cbuf = curdat;
	pbuf = prvdat;
	unsigned short *lines_count;
	unsigned short *pckt_count;
	lines_count = (unsigned short *)animation.buffer_write_pointer;
	animation.buffer_write_pointer += 2;
	pckt_count = (unsigned short *)animation.buffer_write_pointer;

	wend = 0;
	for (h=animation.header.height; h>0; h--) {
		cbf = cbuf;
		pbf = pbuf;
		if (wend == 0) {
			pckt_count = (unsigned short *)animation.buffer_write_pointer;
			animation.buffer_write_pointer += 2;
			(*lines_count)++;
		}
		for (w=animation.header.width;w>0;) {
			for ( k=0; w>0; k++) {
				if ( *(unsigned short *)(pbf+2*(long)k) != *(unsigned short *)(cbf+2*(long)k) ) break;
				w -= 2;
			}
			if (2*(long)k == animation.header.width) {
				wend--;
				cbf += RendererScreenWidth();
				pbf += RendererScreenWidth();
				continue;
			}
			if ( w > 0 ) {
				if (wend != 0) {
					(*pckt_count) = wend;
					pckt_count = (unsigned short *)animation.buffer_write_pointer;
					animation.buffer_write_pointer += 2;
				}
				wendt = 2*k;
				wend = wendt;
				while (wend > 255) {
					*(unsigned char *)animation.buffer_write_pointer = 255;
					animation.buffer_write_pointer++;
					*(unsigned char *)animation.buffer_write_pointer = 0;
					animation.buffer_write_pointer++;
					wend -= 255;
					(*pckt_count)++;
				}
				cbf += wendt;
				pbf += wendt;
				for (nsame=0; nsame<127; nsame++) {
					if (w <= 2) break;
					if ((*(unsigned short *)(pbf+2*nsame+0) == *(unsigned short *)(cbf+2*nsame+0)) &&
						(*(unsigned short *)(pbf+2*nsame+2) == *(unsigned short *)(cbf+2*nsame+2))) {
						break;
					}
					if ( *(unsigned short *)(cbf+2*nsame+2) != *(unsigned short *)(cbf) ) break;
					w -= 2;
				}
				if (nsame > 0) {
					if (nsame < 127) {
						nsame++;
						w -= 2;
					}
					*(unsigned char *)animation.buffer_write_pointer = wend;
					animation.buffer_write_pointer++;
					*(unsigned char *)animation.buffer_write_pointer = -nsame;
					animation.buffer_write_pointer++;
					*(unsigned short *)animation.buffer_write_pointer = *(unsigned short *)cbf;
					animation.buffer_write_pointer+=2;
					pbf += 2*nsame;
					cbf += 2*nsame;
					wend = 0;
					(*pckt_count)++;
				} else {
					if (w == 2) {
						ndiff = 1;
						w -= 2;
					} else {
						for (ndiff=0; ndiff<127; ndiff++) {
							if (w <= 0) break;
							if ( *(unsigned short *)(pbf+2*ndiff) == *(unsigned short *)(cbf+2*ndiff) )  break;
							if ((*(unsigned short *)(cbf+2*(ndiff+1)) == *(unsigned short *)(cbf+2*ndiff)) &&
							(*(unsigned short *)(cbf+2*(ndiff+2)) == *(unsigned short *)(cbf+2*ndiff)) ) {
								break;
							}
							w -= 2;
						}
					}
					if (ndiff>0) {
						*(unsigned char *)animation.buffer_write_pointer = wend;
						animation.buffer_write_pointer++;
						*(unsigned char *)animation.buffer_write_pointer = ndiff;
						animation.buffer_write_pointer++;
						memcpy(animation.buffer_write_pointer, cbf, 2*(long)ndiff);
						animation.buffer_write_pointer += 2*(long)ndiff;
						pbf += 2*(long)ndiff;
						cbf += 2*(long)ndiff;
						wend = 0;
						(*pckt_count)++;
					}
				}
			}
		}
		cbuf += RendererScreenWidth();
		pbuf += RendererScreenWidth();
	}

	if (animation.header.height+wend == 0) {
		(*lines_count) = 1;
		(*pckt_count) = 1;
		*(unsigned char *)animation.buffer_write_pointer = 0;
		animation.buffer_write_pointer++;
		*(unsigned char *)animation.buffer_write_pointer = 0;
		animation.buffer_write_pointer++;
	} else if (wend != 0) {
		animation.buffer_write_pointer -= 2;
		(*lines_count)--;
	}
	// Make the data size even
	animation.buffer_write_pointer = (unsigned char *)(((size_t)animation.buffer_write_pointer + 1) & 0xFFFFFFFE);
	return animation.buffer_write_pointer - blk_begin;
}

/**
 * Compress data into FLI's LC block.
 * @return Returns unpacked size of the block which was compressed.
 */
long anim_make_FLI_LC(unsigned char *curdat, unsigned char *prvdat)
{
	unsigned char *blk_begin;
	blk_begin=animation.buffer_write_pointer;
	unsigned char *cbuf;
	unsigned char *pbuf;
	unsigned char *cbf;
	unsigned char *pbf;
	unsigned char *outptr;
	short h;
	short w;
	short hend;
	short wend;
	short hdim;
	short wendt;
	short k;
	short nsame;
	short ndiff;
	int blksize;

	cbuf = curdat;
	pbuf = prvdat;
	for (hend = animation.header.height; hend>0;  hend--) {
		wend = 0;
		for (w = animation.header.width; w>0; w--) {
			if (cbuf[wend] != pbuf[wend]) break;
			++wend;
		}
		if ( wend != animation.header.width ) break;
		cbuf += RendererScreenWidth();
		pbuf += RendererScreenWidth();
	}
	if (hend != 0) {
		hend = animation.header.height - hend;
		blksize = animation.header.width * (long)(animation.header.height-1);
		cbuf = curdat+blksize;
		pbuf = prvdat+blksize;
		for (h=animation.header.height; h>0; h--) {
			wend = 0;
			for (w=animation.header.width; w>0; w--) {
				if (cbuf[wend] != pbuf[wend]) break;
				wend++;
			}
			if ( wend != animation.header.width ) break;
			cbuf -= RendererScreenWidth();
			pbuf -= RendererScreenWidth();
		}
		hdim = h - hend;
		blksize = animation.header.width * (long)hend;
		cbuf = curdat+blksize;
		pbuf = prvdat+blksize;
		*(unsigned short *)animation.buffer_write_pointer = hend;
		animation.buffer_write_pointer += 2;
		*(unsigned short *)animation.buffer_write_pointer = hdim;
		animation.buffer_write_pointer += 2;

		for (h = hdim; h>0; h--) {
			cbf = cbuf;
			pbf = pbuf;
			outptr = animation.buffer_write_pointer++;
			for (w=animation.header.width; w>0; ) {
				for ( wend=0; w>0; wend++) {
					if ( cbf[wend] != pbf[wend]) break;
					w--;
				}
				wendt = wend;
				if (animation.header.width == wend) continue;
				if ( w <= 0 ) break;
				while ( wend > 255 ) {
					*(unsigned char *)animation.buffer_write_pointer = 255;
					animation.buffer_write_pointer++;
					*(unsigned char *)animation.buffer_write_pointer = 0;
					animation.buffer_write_pointer++;
					wend -= 255;
					(*(unsigned char *)outptr)++;
				}
				cbf += wendt;
				pbf += wendt;
				k = 0;
				nsame = 0;
				while ( w > 1 ) {
					if ( nsame == -127 ) break;
					if ((cbf[k+0] == pbf[k+0]) && (cbf[k+1] == pbf[k+1]) && (cbf[k+2] == pbf[k+2])) break;
					if (cbf[k+1] != cbf[0]) break;
					w--;
					k++;
					nsame--;
				}
				if ( nsame ) {
					if ( nsame != -127 ) {
						nsame--;
						w--;
					}
					*(unsigned char *)animation.buffer_write_pointer = wend;
					animation.buffer_write_pointer++;
					*(unsigned char *)animation.buffer_write_pointer = nsame;
					animation.buffer_write_pointer++;
					*(unsigned char *)animation.buffer_write_pointer = cbf[0];
					cbf -= nsame;
					pbf -= nsame;
					animation.buffer_write_pointer++;
					(*(unsigned char *)outptr)++;
				} else {
					if ( w == 1 ) {
						ndiff = nsame + 1;
						w--;
					} else {
						k = 0;
						ndiff = 0;
						while (w != 0) {
							if ( ndiff == 127 ) break;
							if ((cbf[k+0] == pbf[k+0]) && (cbf[k+1] == pbf[k+1]) && (cbf[k+2] == pbf[k+2]))
								break;
							if ((cbf[k+1] == cbf[k+0]) && (cbf[k+2] == cbf[k+0]) && (cbf[k+3] == cbf[k+0]))
								break;
							w--;
							k++;
							ndiff++;
						}
					}
					if (ndiff != 0) {
						*(unsigned char *)animation.buffer_write_pointer = wend;
						animation.buffer_write_pointer++;
						*(unsigned char *)animation.buffer_write_pointer = ndiff;
						animation.buffer_write_pointer++;
						memcpy(animation.buffer_write_pointer, cbf, ndiff);
						animation.buffer_write_pointer += ndiff;
						cbf += ndiff;
						pbf += ndiff;
						(*(unsigned char *)outptr)++;
					}
				}
			}
			cbuf += RendererScreenWidth();
			pbuf += RendererScreenWidth();
		}
	} else {
		*(short *)animation.buffer_write_pointer = 0;
		animation.buffer_write_pointer += 2;
		*(short *)animation.buffer_write_pointer = 1;
		animation.buffer_write_pointer += 2;
		*(char *)animation.buffer_write_pointer = 0;
		animation.buffer_write_pointer++;
	}
	// Make the data size even
	animation.buffer_write_pointer = (unsigned char *)(((size_t)animation.buffer_write_pointer + 1) & 0xFFFFFFFE);
	return animation.buffer_write_pointer - blk_begin;
}

/*
 * Returns size of the FLI movie frame buffer, for given width
 * and height of animation. The buffer of returned size is big enough
 * to store one frame of any kind (any compression).
 */
long anim_buffer_size(int width,int height,int bpp)
{
	int n = (bpp>>3);
	if (bpp%8) n++;
	return abs(width)*abs(height)*n + 32767;
}

/*
 * Returns size of the FLI movie frame buffer, for given width
 * and height of animation. The buffer of returned size is big enough
 * to store one frame of any kind (any compression).
 */
short anim_format_matches(int width,int height,int bpp)
{
	if (width != animation.header.width) {
		return false;
	} else if (height != animation.header.height) {
		return false;
	} else if (bpp != animation.header.depth) {
		return false;
	}
	return true;
}

short anim_open(char *fname, int arg1, short arg2, int width, int height, int bpp, unsigned int flags)
{
	if ( flags & animation.state_flags ) {
		ERRORLOG("Cannot record movie");
		return false;
	}
	if (flags & 0x01) {
		SYNCLOG("Starting to record new movie, \"%s\".",fname);
		memset(&animation, 0, sizeof(Animation));
		animation.state_flags |= flags;
		animation.videobuf = static_cast<unsigned char *>(calloc(2 * height*width, 1));
		if (animation.videobuf==NULL) {
			ERRORLOG("Cannot allocate video buffer.");
			return false;
		}
		long max_chunk_size = anim_buffer_size(width,height,bpp);
		animation.chunkdata = static_cast<unsigned char *>(calloc(max_chunk_size, 1));
		if (animation.chunkdata==NULL) {
			ERRORLOG("Cannot allocate chunk buffer.");
			return false;
		}
		animation.outfhndl = LbFileOpen(fname, Lb_FILE_MODE_NEW);
		if (!animation.outfhndl) {
			ERRORLOG("Can't open movie file.");
			return false;
		}
		animation.header.dsize = 128;
		animation.header.magic = 0xAF12;
		animation.header.depth = bpp;
		animation.header.flags = 3;
		animation.header.speed = 57;
		animation.header.created = 0;
		animation.header.frames = 0;
		animation.header.width = width;
		animation.header.updated = 0;
		animation.header.aspectx = 6;
		animation.header.height = height;
		animation.header.reserved2 = 0;
		animation.header.creator = 0x464C4942;//'BILF'
		animation.header.aspecty = 5;
		animation.header.updater = 0x464C4942;
		memset(animation.header.reserved3, 0, sizeof(animation.header.reserved3));
		animation.header.oframe1 = 0;
		animation.header.oframe2 = 0;
		memset(animation.header.reserved4, 0, sizeof(animation.header.reserved4));
		animation.compression_level = arg2;
		if ( !anim_write_data(&animation.header, sizeof(AnimFLIHeader)) ) {
			ERRORLOG("Movie write error.");
			LbFileClose(animation.outfhndl);
			return false;
		}
		animation.frame_count = 0;
		animation.buffer_size = height*width + 1024;
		memset(animation.palette, -1, sizeof(animation.palette));
	}
	if (flags & 0x02)  {
		SYNCLOG("Resuming movie recording, \"%s\".",fname);
		animation.state_flags |= flags;
		animation.inpfhndl = LbFileOpen(fname, 2);
		if (!animation.inpfhndl) {
			return false;
		}
		// Reading header
		if (!anim_read_data(&animation.header, sizeof(AnimFLIHeader))) {
			ERRORLOG("Movie header read error.");
			LbFileClose(animation.inpfhndl);
			return false;
		}
		// Now we can allocate chunk buffer
		long max_chunk_size = anim_buffer_size(animation.header.width,animation.header.height,animation.header.depth);
		animation.chunkdata = static_cast<unsigned char *>(calloc(max_chunk_size, 1));
		if (animation.chunkdata==NULL) {
			return false;
		}
		if (!anim_read_data(&animation.chunk, sizeof(AnimFLIChunk))) {
			ERRORLOG("Movie chunk read error.");
			LbFileClose(animation.inpfhndl);
			return false;
		}
		if (animation.chunk.ctype == FLI_PREFIX) {
			if (!anim_read_data(animation.chunkdata, animation.chunk.csize-sizeof(AnimFLIChunk))) {
				ERRORLOG("Movie data read error.");
				LbFileClose(animation.inpfhndl);
				return false;
			}
		} else {
			LbFileSeek(animation.inpfhndl, -sizeof(AnimFLIChunk), Lb_FILE_SEEK_CURRENT);
		}
		animation.frame_count = 0;
	}
	return true;
}

TbBool anim_make_next_frame(unsigned char *screenbuf, unsigned char *palette)
{
	SYNCDBG(7,"Starting");
	unsigned long max_chunk_size;
	unsigned char *dataptr;
	long brun_size;
	long lc_size;
	long ss2_size;
	int width = animation.header.width;
	int height = animation.header.height;
	animation.buffer_write_pointer = animation.chunkdata;
	max_chunk_size = anim_buffer_size(width,height,animation.header.depth);
	memset(animation.chunkdata, 0, max_chunk_size);
	animation.prefix.ctype = 0xF1FAu;
	animation.prefix.nchunks = 0;
	animation.prefix.csize = 0;
	memset(animation.prefix.reserved, 0, sizeof(animation.prefix.reserved));
	AnimFLIPrefix *prefx = (AnimFLIPrefix *)animation.buffer_write_pointer;
	anim_store_data(&animation.prefix, sizeof(AnimFLIPrefix));
	animation.subchunk.ctype = 0;
	animation.subchunk.csize = 0;
	AnimFLIChunk *subchnk = (AnimFLIChunk *)animation.buffer_write_pointer;
	anim_store_data(&animation.subchunk, sizeof(AnimFLIChunk));
	if ( animation.frame_count == 0 ) {
		animation.header.oframe1 = animation.header.dsize;
	} else if ( animation.frame_count == 1 ) {
		animation.header.oframe2 = animation.header.dsize;
	}
	if ( anim_make_FLI_COLOUR256(palette) ) {
		prefx->nchunks++;
		subchnk->ctype = 4;
		subchnk->csize = animation.buffer_write_pointer-(unsigned char *)subchnk;
		animation.subchunk.ctype = 0;
		animation.subchunk.csize = 0;
		subchnk = (AnimFLIChunk *)animation.buffer_write_pointer;
		anim_store_data(&animation.subchunk, sizeof(AnimFLIChunk));
	}
	int scrpoints = animation.header.height * (long)animation.header.width;
	if (animation.frame_count == 0) {
		if ( anim_make_FLI_BRUN(screenbuf) ) {
			prefx->nchunks++;
			subchnk->ctype = FLI_BRUN;
		} else {
			anim_make_FLI_COPY(screenbuf);
			prefx->nchunks++;
			subchnk->ctype = FLI_COPY;
		}
	} else {
		// Determining the best compression method
		dataptr = animation.buffer_write_pointer;
		brun_size = anim_make_FLI_BRUN(screenbuf);
		memset(dataptr, 0, brun_size);
		animation.buffer_write_pointer = dataptr;
		ss2_size = anim_make_FLI_SS2(screenbuf, animation.videobuf);
		memset(dataptr, 0, ss2_size);
		animation.buffer_write_pointer = dataptr;
		lc_size = anim_make_FLI_LC(screenbuf, animation.videobuf);
		if ((lc_size < ss2_size) && (lc_size < brun_size)) {
			// Store the LC compressed data
			prefx->nchunks++;
			subchnk->ctype = FLI_LC;
		} else if (ss2_size < brun_size) {
			// Clear the LC compressed data
			memset(dataptr, 0, lc_size);
			animation.buffer_write_pointer = dataptr;
			// Compress with SS2 method
			anim_make_FLI_SS2(screenbuf, animation.videobuf);
			prefx->nchunks++;
			subchnk->ctype = FLI_SS2;
		} else if ( brun_size < scrpoints+16 ) {
			// Clear the LC compressed data
			memset(dataptr, 0, lc_size);
			animation.buffer_write_pointer = dataptr;
			// Compress with BRUN method
			anim_make_FLI_BRUN(screenbuf);
			prefx->nchunks++;
			subchnk->ctype = FLI_BRUN;
		} else {
			// Clear the LC compressed data
			memset(dataptr, 0, lc_size);
			animation.buffer_write_pointer = dataptr;
			// Store uncompressed frame data
			anim_make_FLI_COPY(screenbuf);
			prefx->nchunks++;
			subchnk->ctype = FLI_COPY;
		}
	}
	subchnk->csize = animation.buffer_write_pointer-(unsigned char *)subchnk;
	prefx->csize = animation.buffer_write_pointer - animation.chunkdata;
	if ( !anim_write_data(animation.chunkdata, animation.buffer_write_pointer-animation.chunkdata) ) {
		//LbSyncLog("Finished frame w/error.\n");
		return false;
	}
	memcpy(animation.videobuf, screenbuf, height*width);
	memcpy(animation.palette, palette, sizeof(animation.palette));
	animation.header.frames++;
	animation.frame_count++;
	animation.header.dsize += animation.buffer_write_pointer-animation.chunkdata;
	//LbSyncLog("Finished frame ok.\n");
	return true;
}

} // local

extern "C" short anim_stop()
{
	SYNCLOG("Finishing movie recording.");
	if ( ((animation.state_flags & 0x01)==0) || (!animation.outfhndl)) {
	  ERRORLOG("Can't stop recording movie");
	  return false;
	}
	LbFileSeek(animation.outfhndl, 0, Lb_FILE_SEEK_BEGINNING);
	animation.header.frames--;
	LbFileWrite(animation.outfhndl, &animation.header, sizeof(AnimFLIHeader));
	if ( LbFileClose(animation.outfhndl) == -1 ) {
		ERRORLOG("Can't close movie file");
		return false;
	}
	animation.outfhndl = nullptr;
	free(animation.chunkdata);
	animation.chunkdata=NULL;
	animation.state_flags = 0;
	return true;
}

extern "C" TbBool anim_record_frame(unsigned char *screenbuf, unsigned char *palette)
{
	if ((animation.state_flags & 0x01)==0) {
		return false;
	} else if (!anim_format_matches(MyScreenWidth/pixel_size,MyScreenHeight/pixel_size,LbGraphicsScreenBPP())) {
		return false;
	}
	return anim_make_next_frame(screenbuf, palette);
}

extern "C" short anim_record()
{
	SYNCDBG(7,"Starting");
	char finalname[255] = "";
	if (LbGraphicsScreenBPP() != 8) {
		ERRORLOG("Cannot record movie in non-8bit screen mode");
		return 0;
	}
	int idx;
	for (idx=0; idx < 10000; idx++) {
		snprintf(finalname, sizeof(finalname), "%s/game%04d.flc","scrshots",idx);
		if (LbFileExists(finalname)) {
			continue;
		}
		return anim_open(finalname, 0, 0, MyScreenWidth/pixel_size,MyScreenHeight/pixel_size,8, 1);
	}
	ERRORLOG("No free file name for recorded movie");
	return 0;
}
