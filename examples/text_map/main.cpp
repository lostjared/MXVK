#include "mxvk/argz.hpp"
#include "mxvk/mxvk.hpp"
#include "mxvk/mxvk_exception.hpp"
#ifdef MXVK_WITH_FFMPEG_CAPTURE
#include "mxvk/mxvk_ff_capture.hpp"
#include <mxwrite.hpp>
#endif
#include "mxvk/mxvk_png.hpp"
#include "mxvk/mxvk_text.hpp"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace example {
    constexpr std::string_view GLYPHS = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    constexpr int ATLAS_COLUMNS = 16;
    constexpr int ATLAS_ROWS = (static_cast<int>(GLYPHS.size()) + ATLAS_COLUMNS - 1) / ATLAS_COLUMNS;
    constexpr int MARGIN = 15;
    constexpr int DEFAULT_FONT_SIZE = 24;
    constexpr std::size_t CHUNK_SIZE = 16;
    constexpr std::size_t MAX_TIMED_CHUNKS_PER_FRAME = 4096;
    using Clock = std::chrono::steady_clock;
    using Microseconds = std::chrono::microseconds;
    using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
    constexpr std::string_view USAGE = "Usage: text_map --text FILE [--delay MICROSECONDS] [--input VIDEO] [--output VIDEO] [options]";

    enum Option { TEXT_FILE = 1000, DELAY, UPPER, LOWER };

    std::vector<std::string> read_words(const std::string &filename) {
        std::ifstream file(filename);
        if (!file) {
            throw mxvk::Exception(std::format("Could not open text file: {}", filename));
        }

        std::vector<std::string> words;
        std::string word;
        for (char byte; file.get(byte);) {
            if (std::isalnum(static_cast<unsigned char>(byte))) {
                word += byte;
            } else if (!word.empty()) {
                words.push_back(std::exchange(word, {}));
            }
        }
        if (file.bad() || !file.eof()) {
            throw mxvk::Exception(std::format("Could not read text file: {}", filename));
        }
        if (!word.empty()) {
            words.push_back(std::move(word));
        }
        return words;
    }

    class ExampleWindow : public mxvk::VK_Window {
        mxvk::VK_Sprite *text_sprite = nullptr;
        int cell_width = 0;
        int cell_height = 0;
        std::vector<std::string> words;
        std::mt19937 random{std::random_device{}()};
        bool upper;
        Microseconds delay;
        std::chrono::time_point<Clock, Microseconds> last_output{};
        std::string pass;
        std::size_t pass_position = 0;
        std::deque<char> visible;
#ifdef MXVK_WITH_FFMPEG_CAPTURE
        mxvk::VK_FF_Capture video;
        std::string video_path;
        std::vector<std::uint8_t> video_pixels;
        int video_width = 0;
        int video_height = 0;
        int video_pitch = 0;
        Clock::duration video_interval{};
        Clock::time_point next_video_frame{};
        Writer writer;
        bool recording = false;
        bool record_this_frame = false;
        std::chrono::duration<double> record_interval{};
        std::chrono::time_point<Clock, std::chrono::duration<double>> record_time{};
        std::chrono::time_point<Clock, std::chrono::duration<double>> next_record_frame{};
        std::deque<bool> record_readbacks;
        int record_width = 0;
        int record_height = 0;
        std::vector<std::uint8_t> scaled_pixels;
        Surface scaled_frame{nullptr, SDL_DestroySurface};
#endif

      public:
        ExampleWindow(const Arguments &args, std::vector<std::string> input_words, Microseconds chunk_delay, bool start_upper) : mxvk::VK_Window("MXVK Text Map", args.width, args.height, args.fullscreen, MXVK_VALIDATION, args.enable_vsync), words(std::move(input_words)), upper(start_upper), delay(chunk_delay) {
            const std::string asset_path = (args.path.empty() || args.path == "." ? std::string(text_map_ASSET_DIR) : args.path) + "/data/";
            const mxvk::Font font(args.font_path.empty() ? asset_path + "font.ttf" : args.font_path, args.font_size_specified ? args.font_size : DEFAULT_FONT_SIZE);
            cell_height = TTF_GetFontLineSkip(font.get());
            std::vector<Surface> glyphs;
            glyphs.reserve(GLYPHS.size());
            for (const char letter : GLYPHS) {
                Surface glyph(TTF_RenderText_Blended(font.get(), &letter, 1, {255, 255, 255, 255}), SDL_DestroySurface);
                if (!glyph) {
                    throw mxvk::Exception(std::format("Could not render glyph '{}': {}", letter, SDL_GetError()));
                }
                cell_width = std::max(cell_width, glyph->w);
                cell_height = std::max(cell_height, glyph->h);
                glyphs.push_back(std::move(glyph));
            }
            Surface atlas(SDL_CreateSurface(cell_width * ATLAS_COLUMNS, cell_height * ATLAS_ROWS, SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
            if (!atlas || !SDL_FillSurfaceRect(atlas.get(), nullptr, 0)) {
                throw mxvk::Exception(std::format("Could not create glyph atlas: {}", SDL_GetError()));
            }
            for (int i = 0; i < static_cast<int>(glyphs.size()); ++i) {
                SDL_Surface *glyph = glyphs[i].get();
                const SDL_Rect position{i % ATLAS_COLUMNS * cell_width, i / ATLAS_COLUMNS * cell_height, glyph->w, glyph->h};
                if (!SDL_SetSurfaceBlendMode(glyph, SDL_BLENDMODE_NONE) || !SDL_BlitSurface(glyph, nullptr, atlas.get(), &position)) {
                    throw mxvk::Exception(std::format("Could not copy glyph into atlas: {}", SDL_GetError()));
                }
            }

            Surface background(nullptr, SDL_DestroySurface);
            if (args.filename.empty()) {
                const std::string image_path = args.texture.empty() ? asset_path + "intro.png" : args.texture;
                background.reset(mxvk::LoadPNG(image_path.c_str()));
                if (!background) {
                    throw mxvk::Exception(std::format("Could not load background image: {}", image_path));
                }
            } else {
#ifdef MXVK_WITH_FFMPEG_CAPTURE
                video_path = args.filename;
                if (!video.open(video_path) || !video.readRgba(video_pixels, video_width, video_height, video_pitch)) {
                    throw mxvk::Exception(std::format("Could not decode the first frame of video: {}", video_path));
                }
                const auto frame_duration = std::chrono::duration<double>(1.0 / video.fps());
                video_interval = std::max(Clock::duration{1}, std::chrono::duration_cast<Clock::duration>(frame_duration));
                background.reset(SDL_CreateSurfaceFrom(video_width, video_height, SDL_PIXELFORMAT_RGBA32, video_pixels.data(), video_pitch));
                if (!background) {
                    throw mxvk::Exception(std::format("Could not create video surface: {}", SDL_GetError()));
                }
#else
                throw mxvk::Exception("Video playback requires an MXVK build with FFmpeg capture support.");
#endif
            }

            const mxvk::VK_Sprite *glyph_atlas = createSprite(atlas.get());
            text_sprite = createSprite(background.get(), asset_path + "sprite.vert.spv", args.fragmentPath.empty() ? asset_path + "fragment.frag.spv" : args.fragmentPath);
            text_sprite->shareOriginalFrameTexture(*glyph_atlas);
#ifdef MXVK_WITH_FFMPEG_CAPTURE
            if (!args.output.empty()) {
                open_recording(args);
            }
#endif
        }

        void run() {
            loop();
#ifdef MXVK_WITH_FFMPEG_CAPTURE
            if (recording) {
                flushFrameReadbacks();
                writer.close();
                recording = false;
            }
#endif
        }

        void event(SDL_Event &e) override {
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE) {
                exit();
            }
        }

        void proc() override {
            const VkExtent2D extent = getSwapchainExtent();
            const int columns = std::max(1, (static_cast<int>(extent.width) - 2 * MARGIN) / cell_width);
            const int rows = std::max(1, (static_cast<int>(extent.height) - 2 * MARGIN) / cell_height);
            const std::size_t capacity = static_cast<std::size_t>(columns) * rows;
            const auto frame_time = Clock::now();
#ifdef MXVK_WITH_FFMPEG_CAPTURE
            update_video(frame_time);
            if (recording) {
                record_time = frame_time;
                if (next_record_frame.time_since_epoch().count() == 0.0) {
                    next_record_frame = record_time;
                }
                record_this_frame = record_time >= next_record_frame;
                setFrameReadbackEnabled(record_this_frame || screenshotEnabled());
            }
#endif
            const auto now = std::chrono::time_point_cast<Microseconds>(frame_time);
            if (last_output.time_since_epoch() == Microseconds::zero()) {
                append_chunk();
                last_output = now;
            } else {
                const std::size_t frame_budget = delay == Microseconds::zero() ? std::max<std::size_t>(1, capacity / CHUNK_SIZE) : MAX_TIMED_CHUNKS_PER_FRAME;
                for (std::size_t count = 0; count < frame_budget && now - last_output >= delay; ++count) {
                    append_chunk();
                    last_output += delay;
                }
                if (now - last_output >= delay) {
                    last_output = now;
                }
            }
            while (visible.size() > capacity) {
                visible.erase(visible.begin(), visible.begin() + columns);
            }

            for (std::size_t i = 0; i < visible.size(); ++i) {
                if (visible[i] == ' ') {
                    continue;
                }
                const auto glyph = static_cast<int>(GLYPHS.find(visible[i]));
                text_sprite->setShaderParams(static_cast<float>(glyph % ATLAS_COLUMNS) / ATLAS_COLUMNS, static_cast<float>(glyph / ATLAS_COLUMNS) / ATLAS_ROWS, 1.0f / ATLAS_COLUMNS, 1.0f / ATLAS_ROWS);
                const int x = MARGIN + static_cast<int>(i % columns) * cell_width;
                const int y = MARGIN + static_cast<int>(i / columns) * cell_height;
                text_sprite->drawSpriteRect(x, y, cell_width, cell_height);
            }
        }

      private:
#ifdef MXVK_WITH_FFMPEG_CAPTURE
        void open_recording(const Arguments &args) {
            const double fps = args.fps > 0.0 ? args.fps : video.is_open() ? video.fps() : 30.0;
            if (fps < std::numeric_limits<float>::min() || fps > std::numeric_limits<float>::max()) {
                throw mxvk::Exception("Recording FPS is outside the range supported by MXWrite.");
            }

            EncodeOptions options;
            if (!args.crf.empty()) {
                options.crf = parse_arg_int(args.crf, "--crf/--cq");
                if (options.crf < 0 || options.crf > 51) {
                    throw mxvk::Exception("Encoder quality must be between 0 and 51.");
                }
            }
            if (!args.encodeCodec.empty()) {
                options.codec = args.encodeCodec;
            }
            if (!args.encodePreset.empty()) {
                options.preset = args.encodePreset;
            }
            options.tune = args.encodeTune;
            options.realtime = args.encodeRealtime;
            options.block_when_full = args.mxwriteBlockWhenFull;

            if (!writer.open(args.output, args.width, args.height, static_cast<float>(fps), options)) {
                throw mxvk::Exception(std::format("Could not open MXWrite output: {}", args.output));
            }
            record_width = args.width;
            record_height = args.height;
            record_interval = std::chrono::duration<double>(1.0 / fps);
            recording = true;
        }

        void onFrameReadbackScheduled() override {
            if (!recording) {
                return;
            }
            record_readbacks.push_back(record_this_frame);
            if (record_this_frame) {
                next_record_frame = std::max(next_record_frame + record_interval, record_time);
            }
        }

        void onFrameReadback(std::vector<std::uint8_t> &pixels, uint32_t width, uint32_t height) override {
            if (record_readbacks.empty()) {
                return;
            }
            const bool write_frame = record_readbacks.front();
            record_readbacks.pop_front();
            if (!write_frame) {
                return;
            }
            if (width == static_cast<uint32_t>(record_width) && height == static_cast<uint32_t>(record_height)) {
                writer.write(pixels.data());
                return;
            }

            if (!scaled_frame) {
                scaled_pixels.resize(static_cast<std::size_t>(record_width) * record_height * 4);
                scaled_frame.reset(SDL_CreateSurfaceFrom(record_width, record_height, SDL_PIXELFORMAT_RGBA32, scaled_pixels.data(), record_width * 4));
            }
            Surface source(SDL_CreateSurfaceFrom(static_cast<int>(width), static_cast<int>(height), SDL_PIXELFORMAT_RGBA32, pixels.data(), static_cast<int>(width) * 4), SDL_DestroySurface);
            if (!source || !scaled_frame || !SDL_StretchSurface(source.get(), nullptr, scaled_frame.get(), nullptr, SDL_SCALEMODE_LINEAR)) {
                throw mxvk::Exception(std::format("Could not scale the MXWrite recording frame: {}", SDL_GetError()));
            }
            writer.write(scaled_pixels.data());
        }

        void onSwapchainAboutToRecreate() override {
            if (recording) {
                flushFrameReadbacks();
            }
        }

        void update_video(Clock::time_point now) {
            if (!video.is_open()) {
                return;
            }
            if (next_video_frame == Clock::time_point{}) {
                next_video_frame = now + video_interval;
                return;
            }
            if (now < next_video_frame) {
                return;
            }

            constexpr int MAX_SKIPPED_FRAMES = 8;
            for (int skipped = 0; skipped < MAX_SKIPPED_FRAMES && now - next_video_frame >= video_interval; ++skipped) {
                if (!video.skip()) {
                    break;
                }
                next_video_frame += video_interval;
            }
            if (!video.readRgba(video_pixels, video_width, video_height, video_pitch)) {
                if ((!video.seek_start() && !video.open(video_path)) || !video.readRgba(video_pixels, video_width, video_height, video_pitch)) {
                    throw mxvk::Exception(std::format("Could not restart video: {}", video_path));
                }
            }
            text_sprite->updateTexture(video_pixels.data(), video_width, video_height, video_pitch);
            next_video_frame = std::max(next_video_frame + video_interval, now);
        }
#endif

        void append_chunk() {
            if (pass_position == pass.size()) {
                std::ranges::shuffle(words, random);
                pass.clear();
                bool uppercase = upper;
                for (const std::string &word : words) {
                    for (const unsigned char byte : word) {
                        pass += static_cast<char>(uppercase ? std::toupper(byte) : std::tolower(byte));
                        if (std::isalpha(byte)) {
                            uppercase = !uppercase;
                        }
                    }
                    pass += ' ';
                }
                upper = !upper;
                pass_position = 0;
            }

            const std::size_t chunk_end = std::min(pass_position + CHUNK_SIZE, pass.size());
            visible.insert(visible.end(), pass.begin() + pass_position, pass.begin() + chunk_end);
            pass_position = chunk_end;
        }
    };

} // namespace example

int main(int argc, char **argv) {
    try {
        Argz<std::string> parser(argc, argv);
        parser.addOptionDoubleValue(example::TEXT_FILE, "text", "text file to scroll").addOptionDoubleValue(example::DELAY, "delay", "microseconds between text chunks (default: 50000)").addOptionDouble(example::UPPER, "upper", "start with uppercase (default)").addOptionDouble(example::LOWER, "lower", "start with lowercase");

        std::string text_file;
        std::string chunk_delay;
        std::vector<std::string> positionals;
        bool upper = true;
        Arguments args = proc_args(
            argc,
            argv,
            parser,
            [&](int option, const Argument<std::string> &argument) {
                switch (option) {
                case example::TEXT_FILE:
                    text_file = argument.arg_value;
                    break;
                case example::DELAY:
                    chunk_delay = argument.arg_value;
                    break;
                case example::UPPER:
                    upper = true;
                    break;
                case example::LOWER:
                    upper = false;
                    break;
                case '-':
                    positionals.push_back(argument.arg_value);
                    break;
                }
            },
            example::USAGE);

        if (!positionals.empty()) {
            if (positionals.size() < 2 || positionals.size() > 3 || !text_file.empty() || !chunk_delay.empty() || (positionals.size() == 3 && !args.filename.empty())) {
                throw ArgException<std::string>("Use --text FILE --delay MICROSECONDS [--input VIDEO], or FILE MICROSECONDS [VIDEO].");
            }
            text_file = positionals[0];
            chunk_delay = positionals[1];
            if (positionals.size() == 3) {
                args.filename = positionals[2];
            }
        }
        if (text_file.empty()) {
            throw ArgException<std::string>("Provide a text file with --text FILE. See --help for options.");
        }
        example::Microseconds::rep delay = 50000;
        if (!chunk_delay.empty()) {
            const char *end = chunk_delay.data() + chunk_delay.size();
            const auto result = std::from_chars(chunk_delay.data(), end, delay);
            if (result.ec != std::errc{} || result.ptr != end || delay < 0) {
                throw ArgException<std::string>("Delay must be a nonnegative integer number of microseconds.");
            }
        }
#ifndef MXVK_WITH_FFMPEG_CAPTURE
        if (!args.filename.empty() || !args.output.empty()) {
            throw mxvk::Exception("--input and --output require an MXVK build with FFmpeg and MXWrite.");
        }
#endif
        if (!args.output.empty()) {
            std::error_code error;
            if (std::filesystem::equivalent(args.output, text_file, error) || (!args.filename.empty() && std::filesystem::equivalent(args.output, args.filename, error))) {
                throw ArgException<std::string>("The output file must differ from the video and text inputs.");
            }
        }
        auto words = example::read_words(text_file);
        if (words.empty()) {
            return EXIT_SUCCESS;
        }
        example::ExampleWindow ex_window(args, std::move(words), example::Microseconds(delay), upper);
        ex_window.run();
    } catch (const mxvk::Exception &e) {
        std::cerr << std::format("mxvk: Exception: {}\n", e.text());
        return EXIT_FAILURE;
    } catch (const ArgException<std::string> &e) {
        std::cerr << std::format("mxvk: Argument Exception: {}\n", e.text());
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
