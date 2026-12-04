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
#include <unordered_map>
#include <utility>
#include <vector>

namespace example {
    constexpr std::u32string_view TWIST_GLYPHS = U"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    constexpr int DEFAULT_ATLAS_COLUMNS = 16;
    constexpr int TAB_WIDTH = 4;
    constexpr int MARGIN = 15;
    constexpr int DEFAULT_FONT_SIZE = 24;
    constexpr std::size_t CHUNK_SIZE = 16;
    constexpr std::size_t MAX_TIMED_CHUNKS_PER_FRAME = 4096;
    using Clock = std::chrono::steady_clock;
    using Microseconds = std::chrono::microseconds;
    using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
    constexpr std::string_view USAGE = "Usage: text_map --text FILE [--delay MICROSECONDS] [--input VIDEO | --image PNG] [--stop] [--output VIDEO] [options]";

    enum Option { TEXT_FILE = 1000, DELAY, UPPER, LOWER, AS_IS, FONT, IMAGE, STOP };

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

    std::u32string read_literal(const std::string &filename) {
        std::ifstream file(filename, std::ios::binary);
        if (!file) {
            throw mxvk::Exception(std::format("Could not open text file: {}", filename));
        }
        std::string bytes;
        for (char byte; file.get(byte);) {
            bytes += byte;
        }
        if (file.bad() || !file.eof()) {
            throw mxvk::Exception(std::format("Could not read text file: {}", filename));
        }

        const std::size_t bom_size = bytes.starts_with("\xEF\xBB\xBF") ? 3 : 0;
        const char *cursor = bytes.data() + bom_size;
        std::size_t remaining = bytes.size() - bom_size;
        std::u32string text;
        while (remaining != 0) {
            char32_t character = SDL_StepUTF8(&cursor, &remaining);
            if (character == U'\0') {
                ++cursor;
                --remaining;
                character = SDL_INVALID_UNICODE_CODEPOINT;
            }
            if (character == U'\r' && remaining != 0 && *cursor == '\n') {
                ++cursor;
                --remaining;
            }
            if (character == U'\r' || character == U'\u0085' || character == U'\u2028' || character == U'\u2029') {
                character = U'\n';
            }
            text += character;
        }
        return text;
    }

    class ExampleWindow : public mxvk::VK_Window {
        mxvk::VK_Sprite *text_sprite = nullptr;
        int cell_width = 0;
        int cell_height = 0;
        int atlas_columns = 0;
        int atlas_rows = 0;
        std::unordered_map<char32_t, int> glyph_indices;
        std::vector<std::string> words;
        std::mt19937 random{std::random_device{}()};
        bool upper;
        Microseconds delay;
        std::chrono::time_point<Clock, Microseconds> last_output{};
        std::u32string pass;
        std::size_t pass_position = 0;
        std::deque<char32_t> visible;
        std::vector<std::size_t> row_starts;
#ifdef MXVK_WITH_FFMPEG_CAPTURE
        mxvk::VK_FF_Capture video;
        std::string video_path;
        std::vector<std::uint8_t> video_pixels;
        int video_width = 0;
        int video_height = 0;
        int video_pitch = 0;
        Clock::duration video_interval{};
        Clock::time_point next_video_frame{};
        bool stop_at_video_end = false;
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
        ExampleWindow(const Arguments &args, std::vector<std::string> input_words, std::u32string literal, Microseconds chunk_delay, bool start_upper) : mxvk::VK_Window("MXVK Text Map", args.width, args.height, args.fullscreen, MXVK_VALIDATION, args.enable_vsync), words(std::move(input_words)), upper(start_upper), delay(chunk_delay), pass(std::move(literal)) {
            const std::string asset_path = (args.path.empty() || args.path == "." ? std::string(text_map_ASSET_DIR) : args.path) + "/data/";
            const mxvk::Font font(args.font_path.empty() ? asset_path + "font.ttf" : args.font_path, args.font_size_specified ? args.font_size : DEFAULT_FONT_SIZE);
            cell_height = TTF_GetFontLineSkip(font.get());
            std::vector<Surface> glyphs;
            const std::u32string_view characters = words.empty() ? std::u32string_view(pass) : TWIST_GLYPHS;
            for (const char32_t character : characters) {
                if (character == U' ' || character == U'\t' || character == U'\n' || !glyph_indices.try_emplace(character, static_cast<int>(glyphs.size())).second) {
                    continue;
                }
                char utf8[5]{};
                const std::size_t length = SDL_UCS4ToUTF8(character, utf8) - utf8;
                Surface glyph(TTF_RenderText_Blended(font.get(), utf8, length, {255, 255, 255, 255}), SDL_DestroySurface);
                if (!glyph) {
                    glyph.reset(TTF_RenderGlyph_Blended(font.get(), character, {255, 255, 255, 255}));
                }
                if (!glyph) {
                    throw mxvk::Exception(std::format("Could not render glyph '{}': {}", utf8, SDL_GetError()));
                }
                cell_width = std::max(cell_width, glyph->w);
                cell_height = std::max(cell_height, glyph->h);
                glyphs.push_back(std::move(glyph));
            }
            cell_width = std::max(1, cell_width);
            cell_height = std::max(1, cell_height);
            VkPhysicalDeviceProperties properties{};
            vkGetPhysicalDeviceProperties(getPhysicalDevice(), &properties);
            const int texture_limit = static_cast<int>(properties.limits.maxImageDimension2D);
            const int max_columns = texture_limit / cell_width;
            const int max_rows = texture_limit / cell_height;
            const int glyph_count = std::max(1, static_cast<int>(glyphs.size()));
            if (max_columns == 0 || max_rows == 0 || (glyph_count - 1) / max_rows >= max_columns) {
                throw mxvk::Exception("The glyph atlas exceeds the device texture limit.");
            }
            atlas_columns = std::clamp(DEFAULT_ATLAS_COLUMNS, 1 + (glyph_count - 1) / max_rows, max_columns);
            atlas_rows = 1 + (glyph_count - 1) / atlas_columns;
            Surface atlas(SDL_CreateSurface(cell_width * atlas_columns, cell_height * atlas_rows, SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
            if (!atlas || !SDL_FillSurfaceRect(atlas.get(), nullptr, 0)) {
                throw mxvk::Exception(std::format("Could not create glyph atlas: {}", SDL_GetError()));
            }
            for (int i = 0; i < static_cast<int>(glyphs.size()); ++i) {
                SDL_Surface *glyph = glyphs[i].get();
                const SDL_Rect position{i % atlas_columns * cell_width, i / atlas_columns * cell_height, glyph->w, glyph->h};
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
            text_sprite = createSprite(background.get(), asset_path + "text_map.vert.spv", args.fragmentPath.empty() ? asset_path + "text_map.frag.spv" : args.fragmentPath);
            text_sprite->shareOriginalFrameTexture(*glyph_atlas);
#ifdef MXVK_WITH_FFMPEG_CAPTURE
            if (!args.output.empty()) {
                open_recording(args);
            }
#endif
        }

        void run([[maybe_unused]] bool stop) {
#ifdef MXVK_WITH_FFMPEG_CAPTURE
            stop_at_video_end = stop;
#endif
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
            if (!update_video(frame_time)) {
                setFrameReadbackEnabled(false);
                exit();
                return;
            }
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
            draw_text(columns, rows);
        }

      private:
        static int next_tab_column(int column, int columns) { return std::min(columns, column + TAB_WIDTH - column % TAB_WIDTH); }

        void draw_text(int columns, int rows) {
            row_starts.clear();
            row_starts.push_back(0);
            int column = 0;
            for (std::size_t i = 0; i < visible.size(); ++i) {
                const char32_t character = visible[i];
                if (character == U'\n') {
                    row_starts.push_back(i + 1);
                    column = 0;
                    continue;
                }
                if (column == columns) {
                    row_starts.push_back(i);
                    column = 0;
                }
                column = character == U'\t' ? next_tab_column(column, columns) : column + 1;
            }

            const std::size_t row_count = row_starts.size();
            const std::size_t first_row = row_count - std::min(row_count, static_cast<std::size_t>(rows));
            row_starts.push_back(visible.size());
            for (std::size_t row = first_row; row < row_count; ++row) {
                column = 0;
                const int y = MARGIN + static_cast<int>(row - first_row) * cell_height;
                for (std::size_t i = row_starts[row]; i < row_starts[row + 1]; ++i) {
                    const char32_t character = visible[i];
                    if (character == U'\n') {
                        break;
                    }
                    if (character == U'\t') {
                        column = next_tab_column(column, columns);
                        continue;
                    }
                    if (character != U' ') {
                        const int glyph = glyph_indices.at(character);
                        text_sprite->setShaderParams(static_cast<float>(glyph % atlas_columns) / atlas_columns, static_cast<float>(glyph / atlas_columns) / atlas_rows, 1.0f / atlas_columns, 1.0f / atlas_rows);
                        text_sprite->drawSpriteRect(MARGIN + column * cell_width, y, cell_width, cell_height);
                    }
                    ++column;
                }
            }
            visible.erase(visible.begin(), visible.begin() + row_starts[first_row]);
        }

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

        bool update_video(Clock::time_point now) {
            if (!video.is_open()) {
                return true;
            }
            if (next_video_frame == Clock::time_point{}) {
                next_video_frame = now + video_interval;
                return true;
            }
            if (now < next_video_frame) {
                return true;
            }

            constexpr int MAX_SKIPPED_FRAMES = 8;
            for (int skipped = 0; skipped < MAX_SKIPPED_FRAMES && now - next_video_frame >= video_interval; ++skipped) {
                if (!video.skip()) {
                    break;
                }
                next_video_frame += video_interval;
            }
            if (!video.readRgba(video_pixels, video_width, video_height, video_pitch)) {
                if (stop_at_video_end) {
                    return false;
                }
                if ((!video.seek_start() && !video.open(video_path)) || !video.readRgba(video_pixels, video_width, video_height, video_pitch)) {
                    throw mxvk::Exception(std::format("Could not restart video: {}", video_path));
                }
            }
            text_sprite->updateTexture(video_pixels.data(), video_width, video_height, video_pitch);
            next_video_frame = std::max(next_video_frame + video_interval, now);
            return true;
        }
#endif

        void append_chunk() {
            if (pass_position == pass.size()) {
                if (!words.empty()) {
                    std::ranges::shuffle(words, random);
                    pass.clear();
                    bool uppercase = upper;
                    for (const std::string &word : words) {
                        for (const unsigned char byte : word) {
                            pass += static_cast<char32_t>(uppercase ? std::toupper(byte) : std::tolower(byte));
                            if (std::isalpha(byte)) {
                                uppercase = !uppercase;
                            }
                        }
                        pass += U' ';
                    }
                    upper = !upper;
                }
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
        parser.addOptionDoubleValue(example::TEXT_FILE, "text", "text file to scroll").addOptionDoubleValue(example::DELAY, "delay", "microseconds between text chunks (default: 50000)").addOptionDouble(example::UPPER, "upper", "start with uppercase (default)").addOptionDouble(example::LOWER, "lower", "start with lowercase").addOptionDouble(example::AS_IS, "as-is", "preserve text order, case, symbols, and line breaks").addOptionDoubleValue(example::FONT, "font", "font file for the scrolling text (default: bundled font.ttf)").addOptionDoubleValue(example::IMAGE, "image", "PNG image to reveal through the text");
        parser.addOptionDouble(example::STOP, "stop", "exit at the end of the input video and finalize any recording");

        std::string text_file;
        std::string chunk_delay;
        std::string font_path;
        std::string image_path;
        std::vector<std::string> positionals;
        bool upper = true;
        bool as_is = false;
        bool stop = false;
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
                case example::AS_IS:
                    as_is = true;
                    break;
                case example::FONT:
                    font_path = argument.arg_value;
                    break;
                case example::IMAGE:
                    image_path = argument.arg_value;
                    if (image_path.empty()) {
                        throw ArgException<std::string>("Provide a PNG file with --image PNG.");
                    }
                    break;
                case example::STOP:
                    stop = true;
                    break;
                case '-':
                    positionals.push_back(argument.arg_value);
                    break;
                }
            },
            example::USAGE);

        if (!font_path.empty()) {
            args.font_path = font_path;
        }
        if (!positionals.empty()) {
            if (positionals.size() < 2 || positionals.size() > 3 || !text_file.empty() || !chunk_delay.empty() || (positionals.size() == 3 && !args.filename.empty())) {
                throw ArgException<std::string>("Use --text FILE --delay MICROSECONDS [--input VIDEO | --image PNG], or FILE MICROSECONDS [VIDEO].");
            }
            text_file = positionals[0];
            chunk_delay = positionals[1];
            if (positionals.size() == 3) {
                args.filename = positionals[2];
            }
        }
        if (!image_path.empty()) {
            if (!args.filename.empty()) {
                throw ArgException<std::string>("Choose either --image PNG or a video input.");
            }
            args.texture = std::move(image_path);
        }
        if (text_file.empty()) {
            throw ArgException<std::string>("Provide a text file with --text FILE. See --help for options.");
        }
        if (stop && args.filename.empty()) {
            throw ArgException<std::string>("--stop requires a video input.");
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
            const std::string &media_path = args.filename.empty() ? args.texture : args.filename;
            if (std::filesystem::equivalent(args.output, text_file, error) || (!media_path.empty() && std::filesystem::equivalent(args.output, media_path, error))) {
                throw ArgException<std::string>("The output file must differ from the text and media inputs.");
            }
        }
        std::vector<std::string> words;
        std::u32string literal;
        if (as_is) {
            literal = example::read_literal(text_file);
        } else {
            words = example::read_words(text_file);
        }
        if (words.empty() && literal.empty()) {
            return EXIT_SUCCESS;
        }
        example::ExampleWindow ex_window(args, std::move(words), std::move(literal), example::Microseconds(delay), upper);
        ex_window.run(stop);
    } catch (const mxvk::Exception &e) {
        std::cerr << std::format("mxvk: Exception: {}\n", e.text());
        return EXIT_FAILURE;
    } catch (const ArgException<std::string> &e) {
        std::cerr << std::format("mxvk: Argument Exception: {}\n", e.text());
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
