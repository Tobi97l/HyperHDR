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
		auto check = [&](const char* name, int expected, int margin, int top, int bottom, bool captions = false)
		{
			for (int y = 0; y < height; ++y)
				for (int x = 0; x < width; ++x)
				{
					const bool content = x >= margin && x < width - margin && y >= top && y < height - bottom;
					const bool text = captions && y == height - 3 && x > width / 3 && x < 2 * width / 3;
					image(x, y) = content || text ? ColorRgb{ 255, 80, 10 } : ColorRgb{ 5, 5, 5 };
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
	}
	return failures ? 1 : 0;
}
