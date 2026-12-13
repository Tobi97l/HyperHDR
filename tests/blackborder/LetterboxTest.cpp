#include <blackborder/BlackBorderDetector.h>
#include <iostream>

int main()
{
	const hyperhdr::BlackBorderDetector detector(0.05);
	int failures = 0;
	for (const int width : { 160, 321, 1920 })
	{
		const int height = width * 9 / 16;
		const int bar = height / 8;
		Image<ColorRgb> image(width, height);
		auto check = [&](const char* name, int expected, int margin, int top, int bottom,
			bool captions = false, bool title = false, bool camera = false)
		{
			for (int y = 0; y < height; ++y)
				for (int x = 0; x < width; ++x)
				{
					const bool content = x >= margin && x < width - margin && y >= top && y < height - bottom;
					const bool text = captions && y == height - 3 && x > width / 3 && x < 2 * width / 3;
					const bool watermark = title && x >= width * 78 / 100 && x < width * 97 / 100 &&
						y >= height * 4 / 100 && y < height * 7 / 100;
					const bool webcam = camera && x >= width * 86 / 100 && y >= height * 3 / 4;
					image(x, y) = content || text || watermark || webcam ? ColorRgb{ 255, 80, 10 } : ColorRgb{ 5, 5, 5 };
				}
			const auto result = detector.process_letterbox(image);
			if (detector.isBlackFrame(image) != (top == height))
			{
				std::cerr << name << ": incorrect blackout classification\n";
				++failures;
			}
			if (result.unknown != (expected < 0) || result.horizontalSize != expected || result.verticalSize != 0)
			{
				std::cerr << name << " at width " << width << ": expected " << expected << ", got " << result.horizontalSize << '\n';
				++failures;
			}
		};

		check("black", -1, 0, height, 0);
		// At 5%, every channel must be below ceil(255 * 0.05) = 13.
		image(width - 1, height - 1) = { 12, 12, 12 };
		if (!detector.isBlackFrame(image)) ++failures;
		image(width - 1, height - 1).blue = 13;
		if (detector.isBlackFrame(image)) ++failures;
		check("full frame", 0, 0, 0, 0);
		check("bright centre", -1, width / 3, bar, bar);
		check("wide centred window", -1, width / 10, bar, bar);
		check("asymmetric", -1, 0, bar, 2 * bar);
		check("letterbox", bar, 0, bar, bar);
		check("rounding", bar, 0, bar + 1, bar);
		check("subtitles", bar, 0, bar, bar, true);
		const int streamBar = height * 15 / 100;
		check("watermark", streamBar, 0, streamBar, streamBar, false, true);
		check("webcam", streamBar, 0, streamBar, streamBar, false, false, true);
		check("stream", streamBar, 0, streamBar + 1, streamBar, false, true, true);
		check("fullscreen stream", 0, 0, 0, 0, false, true, true);
		check("centre with overlays", -1, width / 3, bar, bar, false, true, true);
		check("wide window with webcam", -1, width / 10, bar, bar, false, false, true);
	}
	return failures ? 1 : 0;
}
