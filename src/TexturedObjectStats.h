//
//  TexturedObjectStats.h
//  CollectionTable
//
//  Created by Oriol Ferrer Mesià on 11/10/14.
//
//

#pragma once

#include "ofMain.h"
#include "TexturedObject.h"
#include "ofxTimeMeasurements.h"
#include <chrono>
#include <list>

// Registration, removal, and stats refreshes run on the app thread.
class TexturedObjectStats{

public:

	static TexturedObjectStats& one(); //singleton

	TexturedObjectStats() = default;
	TexturedObjectStats(const TexturedObjectStats&) = delete;
	TexturedObjectStats& operator=(const TexturedObjectStats&) = delete;

	void addTextureObject(TexturedObject * obj);
	void removeTextureObject(TexturedObject * obj);

	void update(); // Force an immediate full refresh.
	void draw(int x, int y);

	std::string getStatsAsText();
	static std::string bytesToHumanReadable(uint64_t bytes, int decimalPrecision);

private:

	struct Totals{
		int loadedTexturesCount = 0;
		int loadedTextureRealCount = 0;
		int countBySize[TEXTURE_OBJECT_NUM_SIZES] = {};
		uint64_t bytesInGPU = 0;
	};

	using Clock = std::chrono::steady_clock;
	void startScan(Clock::time_point now);
	void scanTextures(size_t imageBudget);
	static std::string formatStats(const Totals & totals);

	// List iterators stay valid as other objects are registered or removed.
	std::list<TexturedObject*> objects;
	std::unordered_map<TexturedObject*, std::list<TexturedObject*>::iterator> registrations;
	std::list<TexturedObject*>::iterator nextObject = objects.end();
	size_t nextImage = 0;
	bool scanInProgress = false;
	Clock::time_point lastScanStart;
	uint64_t lastSampleFrame = std::numeric_limits<uint64_t>::max();
	Totals pending;
	std::string cachedStats;

};

