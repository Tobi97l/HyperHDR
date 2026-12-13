#include <algorithm>
#include <array>
#include <bit>

// BlackBorders includes
#include <blackborder/BlackBorderDetector.h>
#include <cmath>

using namespace hyperhdr;

BlackBorderDetector::BlackBorderDetector(double threshold)
	: _blackborderThreshold(calculateThreshold(threshold))
{
}

uint8_t BlackBorderDetector::calculateThreshold(double threshold)
{
	int rgbThreshold = int(std::ceil(threshold * 255));

	if (rgbThreshold < 0)
		rgbThreshold = 0;
	else if (rgbThreshold > 255)
		rgbThreshold = 255;

	uint8_t blackborderThreshold = uint8_t(rgbThreshold);

	return blackborderThreshold;
}

bool BlackBorder::operator== (const BlackBorder& other) const
{
	if (unknown)
	{
		return other.unknown;
	}

	return (other.unknown == false) && (horizontalSize == other.horizontalSize) && (verticalSize == other.verticalSize);
}

BlackBorder BlackBorderDetector::process(const Image<ColorRgb>& image) const
{
	// test centre and 33%, 66% of width/height
	// 33 and 66 will check left and top
	// centre will check right and bottom sides
	int width = image.width();
	int height = image.height();
	int width33percent = width / 3;
	int height33percent = height / 3;
	int width66percent = width33percent * 2;
	int height66percent = height33percent * 2;
	int xCenter = width / 2;
	int yCenter = height / 2;


	int firstNonBlackXPixelIndex = -1;
	int firstNonBlackYPixelIndex = -1;

	width--; // remove 1 pixel to get end pixel index
	height--;

	// find first X pixel of the image
	for (int x = 0; x < width33percent; ++x)
	{
		if (!isBlack(image((width - x), yCenter))
			|| !isBlack(image(x, height33percent))
			|| !isBlack(image(x, height66percent)))
		{
			firstNonBlackXPixelIndex = x;
			break;
		}
	}

	// find first Y pixel of the image
	for (int y = 0; y < height33percent; ++y)
	{
		if (!isBlack(image(xCenter, (height - y)))
			|| !isBlack(image(width33percent, y))
			|| !isBlack(image(width66percent, y)))
		{
			firstNonBlackYPixelIndex = y;
			break;
		}
	}

	// Construct result
	BlackBorder detectedBorder{};

	detectedBorder.unknown = firstNonBlackXPixelIndex == -1 || firstNonBlackYPixelIndex == -1;
	detectedBorder.horizontalSize = firstNonBlackYPixelIndex;
	detectedBorder.verticalSize = firstNonBlackXPixelIndex;

	return detectedBorder;
}


///
/// classic detection mode (topleft single line mode)
BlackBorder BlackBorderDetector::process_classic(const Image<ColorRgb>& image) const
{
	// only test the topleft third of the image
	int width = image.width() / 3;
	int height = image.height() / 3;
	int maxSize = std::max(width, height);

	int firstNonBlackXPixelIndex = -1;
	int firstNonBlackYPixelIndex = -1;

	// find some pixel of the image
	for (int i = 0; i < maxSize; ++i)
	{
		int x = std::min(i, width);
		int y = std::min(i, height);

		const ColorRgb& color = image(x, y);
		if (!isBlack(color))
		{
			firstNonBlackXPixelIndex = x;
			firstNonBlackYPixelIndex = y;
			break;
		}
	}

	// expand image to the left
	for (; firstNonBlackXPixelIndex > 0; --firstNonBlackXPixelIndex)
	{
		const ColorRgb& color = image(firstNonBlackXPixelIndex - 1, firstNonBlackYPixelIndex);
		if (isBlack(color))
		{
			break;
		}
	}

	// expand image to the top
	for (; firstNonBlackYPixelIndex > 0; --firstNonBlackYPixelIndex)
	{
		const ColorRgb& color = image(firstNonBlackXPixelIndex, firstNonBlackYPixelIndex - 1);
		if (isBlack(color))
		{
			break;
		}
	}

	// Construct result
	BlackBorder detectedBorder{};

	detectedBorder.unknown = firstNonBlackXPixelIndex == -1 || firstNonBlackYPixelIndex == -1;
	detectedBorder.horizontalSize = firstNonBlackYPixelIndex;
	detectedBorder.verticalSize = firstNonBlackXPixelIndex;

	return detectedBorder;
}


bool BlackBorderDetector::isBlackFrame(const Image<ColorRgb>& image) const
{
	// Check all packed RGB channels, including the centre skipped by the edge probes.
	const auto* pixels = image.rawMem();
	const auto bytes = static_cast<size_t>(image.width()) * image.height() * 3;
	return bytes != 0 && std::all_of(pixels, pixels + bytes,
		[this](uint8_t channel) { return channel < _blackborderThreshold; });
}

/// Letterbox detection: require matching edges across both sides of the frame.
BlackBorder BlackBorderDetector::process_letterbox(const Image<ColorRgb>& image) const
{
	const int width = image.width();
	const int height = image.height();
	const BlackBorder unknown{ true, -1, 0 };
	if (width < 12 || height < 3)
		return unknown;

	// Probe the outer thirds, leaving the centre free for titles and subtitles.
	// Start the tolerance window only at an edge spanning both sides of a row.
	const int tolerance = std::max(1, height / 200);
	int firstEdge = -1;
	std::array<unsigned, 4> hits{}; // top left, top right, bottom left, bottom right
	for (int y = 0; y < height / 3; ++y)
	{
		std::array<unsigned, 4> row{};
		for (int i = 0; i < 4; ++i)
		{
			const int x = (2 * i + 1) * width / 24;
			const int oppositeX = width - 1 - x;
			const int oppositeY = height - 1 - y;
			const unsigned bit = 1u << i;
			if (!isBlack(image(x, y))) row[0] |= bit;
			if (!isBlack(image(oppositeX, y))) row[1] |= bit;
			if (!isBlack(image(x, oppositeY))) row[2] |= bit;
			if (!isBlack(image(oppositeX, oppositeY))) row[3] |= bit;
		}

		if (firstEdge < 0)
		{
			// Discard isolated overlays entirely: a webcam at the bottom edge
			// must neither imply fullscreen nor contribute hits to the film edge.
			if (!(row[0] && row[1]) && !(row[2] && row[3]))
				continue;
			if (y == 0)
				return { false, 0, 0 };
			firstEdge = y;
		}
		for (size_t corner = 0; corner < hits.size(); ++corner)
			hits[corner] |= row[corner];

		// Even a wide centred window can cover three probes per corner.
		// Require the outermost column on each side at the top or bottom.
		const bool reachesLeft = (hits[0] | hits[2]) & 1u;
		const bool reachesRight = (hits[1] | hits[3]) & 1u;
		if (reachesLeft && reachesRight &&
			std::all_of(hits.begin(), hits.end(), [](unsigned mask) { return std::popcount(mask) >= 3; }))
			return { false, firstEdge, 0 };
		if (y - firstEdge >= tolerance)
			return unknown;
	}
	return unknown;
}

///
/// osd detection mode (find x then y at detected x to avoid changes by osd overlays)
BlackBorder BlackBorderDetector::process_osd(const Image<ColorRgb>& image) const
{
	// find X position at height33 and height66 we check from the left side, Ycenter will check from right side
	// then we try to find a pixel at this X position from top and bottom and right side from top
	int width = image.width();
	int height = image.height();
	int width33percent = width / 3;
	int height33percent = height / 3;
	int height66percent = height33percent * 2;
	int yCenter = height / 2;


	int firstNonBlackXPixelIndex = -1;
	int firstNonBlackYPixelIndex = -1;

	width--; // remove 1 pixel to get end pixel index
	height--;

	// find first X pixel of the image
	int x;
	for (x = 0; x < width33percent; ++x)
	{
		if (!isBlack(image((width - x), yCenter))
			|| !isBlack(image(x, height33percent))
			|| !isBlack(image(x, height66percent)))
		{
			firstNonBlackXPixelIndex = x;
			break;
		}
	}

	// find first Y pixel of the image
	for (int y = 0; y < height33percent; ++y)
	{
		// left side top + left side bottom + right side top  +  right side bottom
		if (!isBlack(image(x, y))
			|| !isBlack(image(x, (height - y)))
			|| !isBlack(image((width - x), y))
			|| !isBlack(image((width - x), (height - y))))
		{
			//					std::cout << "y " << y << " lt " << int(isBlack(color1)) << " lb " << int(isBlack(color2)) << " rt " << int(isBlack(color3)) << " rb " << int(isBlack(color4)) << std::endl;
			firstNonBlackYPixelIndex = y;
			break;
		}
	}

	// Construct result
	BlackBorder detectedBorder{};
	detectedBorder.unknown = firstNonBlackXPixelIndex == -1 || firstNonBlackYPixelIndex == -1;
	detectedBorder.horizontalSize = firstNonBlackYPixelIndex;
	detectedBorder.verticalSize = firstNonBlackXPixelIndex;
	return detectedBorder;
}
