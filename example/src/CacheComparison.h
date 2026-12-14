#pragma once

#include "MyTexturedObject.h"
#include "ofxDearImGui.h"

class CacheComparison{
public:
	void setup(const vector<MyTexturedObject *> & sources);
	void update(const vector<MyTexturedObject *> & sources, int filter, uint64_t budget);
	void draw(bool & showComparison);
	void reload();
	void hide();
	void exit();
	bool busy() const { return loading; }

	const string directory = ofToDataPath("mipmapCache", true);

private:
	struct Frame{
		float ms;
		int level;
	};

	struct Sample{
		MyTexturedObject * object = nullptr;
		ofEventListeners listeners;
		vector<Frame> frames;
		float drawableMs = -1;
		float loadedMs = -1;
		float firstFrame = 0;
		bool failed = false;

		void setup();
		void request(const MyTexturedObject & source, int filter);
		void update(float now);
		void release();
		void setLevel(int level);
	};

	void drawSample(Sample & sample, const char * title, float width, float height);
	ofxDearImGui gui;
	ImFont * heading = nullptr;
	Sample off, on;
	vector<string> names;
	int selected = 0;
	int run = 0;
	bool requested = true;
	bool loading = false;
	float repeatAt = 0;
	float replayAt = 0;
	float duration = 0;
	float playhead = 0;
	bool playing = false;
};
