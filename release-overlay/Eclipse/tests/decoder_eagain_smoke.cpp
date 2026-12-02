#include "../app/streaming/video/decodertracking.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
}

#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

struct Timing { int64_t id; };

int main() {
    const AVCodec* encoder = avcodec_find_encoder(AV_CODEC_ID_MPEG2VIDEO);
    const AVCodec* decoder = avcodec_find_decoder(AV_CODEC_ID_MPEG2VIDEO);
    assert(encoder && decoder);
    AVCodecContext* enc = avcodec_alloc_context3(encoder);
    AVCodecContext* dec = avcodec_alloc_context3(decoder);
    assert(enc && dec);
    enc->width = dec->width = 64;
    enc->height = dec->height = 64;
    enc->pix_fmt = AV_PIX_FMT_YUV420P;
    enc->time_base = {1, 60};
    enc->framerate = {60, 1};
    enc->bit_rate = 500000;
    enc->gop_size = 12;
    enc->max_b_frames = 0;
#ifdef AV_CODEC_FLAG_COPY_OPAQUE
    dec->flags |= AV_CODEC_FLAG_COPY_OPAQUE;
#endif
    assert(avcodec_open2(enc, encoder, nullptr) == 0);
    assert(avcodec_open2(dec, decoder, nullptr) == 0);

    AVFrame* input = av_frame_alloc();
    AVFrame* output = av_frame_alloc();
    AVPacket* encoded = av_packet_alloc();
    assert(input && output && encoded);
    input->format = enc->pix_fmt;
    input->width = enc->width;
    input->height = enc->height;
    assert(av_frame_get_buffer(input, 32) == 0);
    std::vector<AVPacket*> packets;
    auto collect = [&] {
        while (avcodec_receive_packet(enc, encoded) == 0) {
            AVPacket* copy = av_packet_clone(encoded);
            assert(copy);
            packets.push_back(copy);
            av_packet_unref(encoded);
        }
    };
    for (int i = 0; i < 96; ++i) {
        assert(av_frame_make_writable(input) == 0);
        for (int y = 0; y < input->height; ++y)
            std::memset(input->data[0] + y * input->linesize[0], 16 + i % 200, input->width);
        input->pts = i;
        assert(avcodec_send_frame(enc, input) == 0);
        collect();
    }
    assert(avcodec_send_frame(enc, nullptr) == 0);
    collect();
    assert(packets.size() == 96);

    eclipse::FrameTracker<Timing, 32> timings;
    int decoded = 0;
    bool sawEagain = false;
    auto drain = [&] {
        int result;
        while ((result = avcodec_receive_frame(dec, output)) == 0) {
            int64_t id = output->pts;
#ifdef AV_CODEC_FLAG_COPY_OPAQUE
            if (output->opaque_ref && output->opaque_ref->size == sizeof(id))
                std::memcpy(&id, output->opaque_ref->data, sizeof(id));
#endif
            Timing timing {};
            assert(timings.take(id, timing) && timing.id == id);
            ++decoded;
            av_frame_unref(output);
        }
        assert(result == AVERROR(EAGAIN) || result == AVERROR_EOF);
    };
    for (size_t i = 0; i < packets.size(); ++i) {
        AVPacket* packet = packets[i];
        const int64_t id = static_cast<int64_t>(i) + 1;
        packet->pts = id;
        packet->dts = AV_NOPTS_VALUE;
#ifdef AV_CODEC_FLAG_COPY_OPAQUE
        packet->opaque_ref = av_buffer_alloc(sizeof(id));
        assert(packet->opaque_ref);
        std::memcpy(packet->opaque_ref->data, &id, sizeof(id));
#endif
        const uint8_t* payload = packet->data;
        for (;;) {
            const int result = avcodec_send_packet(dec, packet);
            if (result == AVERROR(EAGAIN)) {
                sawEagain = true;
                // FFmpeg has not consumed the packet. Retry this exact packet
                // after draining output, without releasing its owned payload.
                assert(packet->data == payload && packet->pts == id);
                drain();
                continue;
            }
            assert(result == 0);
            timings.insert(id, {id});
            av_packet_free(&packet);
            packets[i] = nullptr;
            break;
        }
    }
    assert(sawEagain);
    drain();
    assert(avcodec_send_packet(dec, nullptr) == 0);
    drain();
    assert(decoded == 96 && timings.size() == 0);

    av_packet_free(&encoded);
    av_frame_free(&input);
    av_frame_free(&output);
    avcodec_free_context(&enc);
    avcodec_free_context(&dec);
}
