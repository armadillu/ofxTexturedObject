#include "ofApp.h"
#include "TexturedObject.h"
#include "TexturedObjectStats.h"

int numObj = 300;
float objSize = 150; //pix


void ofApp::setup(){

	CustomApp::setup();

	// LISTENERS
	ofAddListener(screenSetup.setupChanged, this, &ofApp::setupChanged);

	ofEnableArbTex();
	ofDisableArbTex();

	screen = new ofRectangle(0,0,0,0);

	#if CHECK_MEM_USE
	memPlot = new ofxHistoryPlot(NULL, "RAM", 1000, false);
	memPlot->setLowerRange(0);
	memPlot->setColor( ofColor(0,255,0) ); //color of the plot line
	memPlot->setShowNumericalInfo(true);  //show the current value and the scale in the plot
	memPlot->setRespectBorders(true);	   //dont let the plot draw on top of text
	memPlot->setLineWidth(1);				//plot line width
	memPlot->setBackgroundColor(ofColor(0,220)); //custom bg color
	//custom grid setup
	memPlot->setDrawGrid(true);
	memPlot->setGridColor(ofColor(30)); //grid lines color
	memPlot->setGridUnit(14);
	#endif

	// Setup TexturedObjectConfig /////////////////////////

	loading = new ofTexture();
	ofLoadImage(*loading, "TexturedObjectStates/loading.png");
	cancel = new ofTexture();
	ofLoadImage(*cancel, "TexturedObjectStates/canceling.png");
	error = new ofTexture();
	ofLoadImage(*error, "TexturedObjectStates/error.png");
	missing = new ofTexture();
	ofLoadImage(*missing, "TexturedObjectStates/missing.png");

	vector<ofTexture*> loadingTexs;
	loadingTexs.push_back(loading);
	TexturedObjectConfig::one().setTextures(missing, error, cancel, loadingTexs);

	// Setup ProgressiveTextureLoadQueue /////////////////////////

	ProgressiveTextureLoadQueue * q = ProgressiveTextureLoadQueue::instance();
	q->setVerbose(false);

	q->setMipmapCache(comparison.directory, uint64_t(cacheBudgetMiB) << 20);

	// Setup our TexturedObjects /////////////////////////////////

	ofDirectory dir;
	dir.allowExt("jpeg");
	dir.allowExt("jpg");
	dir.allowExt("png");

	dir.listDir("images");
	int n = dir.size();
	for(int i = 0; i < n; i++){
		imagePaths.push_back(dir.getPath(i));
	}

	//create TextureObjects
	for(auto & path : imagePaths){
		MyTexturedObject* o = new MyTexturedObject();
		if(o->setup(path)){
			textureObjects.push_back(o);
		}else{
			ofLogWarning("ofxTexturedObject") << "Skipping unreadable image " << path;
			o->deleteWithGC();
		}
	}

	//create Screen Objects
	for(int i = 0; !textureObjects.empty() && i < numObj; i++){
		MyScreenObject* o = new MyScreenObject();
		auto randomTexObject = textureObjects[i%(textureObjects.size())];
		o->setup(randomTexObject, screen, objSize);
		screenObjects.push_back(o);
	}

	comparison.setup(textureObjects);
	ofLogNotice("ofxTexturedObject") << "Mipmap cache directory " << comparison.directory;

	maxTexRequestsPerFrame = 20;
	RUI_NEW_GROUP("TEXTURE LOADER");
	RUI_SHARE_PARAM(texLoadTimePerFrame, 0.001, 10);
	RUI_SHARE_PARAM(texUnloadDelay, 0.0, 10);
	RUI_SHARE_PARAM(bytesPerLoop, 1, 1024 * 1024);
	RUI_SHARE_PARAM(maxTexRequestsPerFrame, 1, 200);
	RUI_NEW_COLOR();
	RUI_SHARE_PARAM(maxThreads, 1, 40);

	RUI_SHARE_PARAM(loadMipMaps);
	vector<string> list;
	list.push_back("RESIZE_NEAREST");
	list.push_back("RESIZE_LINEAR");
	list.push_back("RESIZE_CUBIC");
	list.push_back("RESIZE_AREA");
	list.push_back("RESIZE_LANCZOS4");
	resizeQuality = ofxProgressiveTextureLoad::RESIZE_NEAREST;
	RUI_SHARE_ENUM_PARAM(resizeQuality, ofxProgressiveTextureLoad::RESIZE_NEAREST, ofxProgressiveTextureLoad::RESIZE_LANCZOS4, list );

	RUI_NEW_GROUP("MIPMAP CACHE");
	RUI_SHARE_PARAM(useMipmapCache);
	RUI_SHARE_PARAM(cacheBudgetMiB, 1, 4096);
	RUI_SHARE_PARAM(comparisonUploadMs, 0.02, 10.0);
	RUI_SHARE_PARAM(previewLongEdge, 1, 2048);

	RUI_NEW_GROUP("APP");

	RUI_SHARE_PARAM(speedFactor, 0.00, 500);
	RUI_SHARE_PARAM(resetAll);
	RUI_SHARE_PARAM(windowSizeX, 10, 1200);
	RUI_SHARE_PARAM(windowSizeY, 10, 1200);

	RUI_LOAD_FROM_XML();

	TIME_SAMPLE_SET_FRAMERATE(60);
	TIME_SAMPLE_ENABLE();
	TIME_SAMPLE_GET_INSTANCE()->setAutoDraw(false);
	TIME_SAMPLE_SET_DRAW_LOCATION(TIME_MEASUREMENTS_TOP_RIGHT);
}


void ofApp::update(){

	if(wasComparing != showComparison){
		wasComparing = showComparison;
		TIME_SAMPLE_GET_INSTANCE()->setAutoDraw(!showComparison);
		if(showComparison) comparison.reload();
		else if(!comparison.busy()) comparison.hide();
	}
	// ofxTimeMeasurements drains GPU queries when it draws the moving-scene overlay.
	if(!showComparison){ TSGL_START_NIF("gl u"); }

	float dt = 0.016666;
	#if CHECK_MEM_USE
	mem.update();
	if(ofGetFrameNum()%3 == 1){
		memPlot->update(mem.getProcessMemory());
	}
	#endif

	screen->x = ofGetMouseX();
	screen->y = ofGetMouseY();
	screen->width = windowSizeX;
	screen->height = windowSizeY;

	//UPDATE ProgressiveTextureLoadQueue settings
	ProgressiveTextureLoadQueue * q = ProgressiveTextureLoadQueue::instance();
	const bool comparing = showComparison || comparison.busy();
	const uint64_t budget = uint64_t(cacheBudgetMiB) << 20;
	q->setMipmapCache(comparison.directory, useMipmapCache ? budget : 0);
	q->setFirstDrawableMipSize(previewLongEdge);
	q->setTargetTimePerFrame(comparing ? comparisonUploadMs : texLoadTimePerFrame);	//spend at most 'x' milis loading textures per frame
	q->setBytesPerLoop(bytesPerLoop);
	q->setMaximumRequestsPerFrame(comparing ? 2 : maxTexRequestsPerFrame);
	q->setMaxThreads(comparing ? 2 : maxThreads); //N threads loading images in the bg
	TexturedObjectConfig::one().setDefaultTextureUnloadDelay(texUnloadDelay);

	if(resetAll){
		for(auto s : screenObjects){
			s->setPosition(ofRandom(ofGetWidth()), ofRandom(ofGetHeight() - 200) );
		}
		resetAll = false;
		RUI_PUSH_TO_CLIENT();
	}

	TS_START("texObjects");
	float timeNow = ofGetElapsedTimef();
	for(auto s : textureObjects){
		s->setResizeQuality(resizeQuality);
		s->update(timeNow);
	}
	TS_STOP("texObjects");

	TS_START_NIF("screenObjects");
	if(comparing){
		comparison.update(textureObjects, resizeQuality, budget);
		if(!showComparison && !comparison.busy()) comparison.hide();
	}else{
		for(auto s : screenObjects){
			s->update(dt, speedFactor, loadMipMaps);
		}
	}
	TS_STOP_NIF("screenObjects");

	if(!showComparison){ TSGL_STOP_NIF("gl u"); }
}


void ofApp::draw(){

	if(showComparison){
		comparison.draw(showComparison);
		return;
	}

	ofSetColor(255);
	ofNoFill();
	ofDrawRectangle(*screen);
	ofFill();

	for(auto s : screenObjects){
		s->draw();
	}

	ofDrawBitmapStringHighlight(string("[M] Cache comparison     Moving objects  /  disk cache ") +
		(useMipmapCache && loadMipMaps ? "on" : "off"), 20, 18);
	int y = 40;
	int x = 20;

	TexturedObjectStats::one().draw(x, y);
	y += 16 * 4 + 4;

	ProgressiveTextureLoadQueue::instance()->draw(x, y);
	y += 52 + ProgressiveTextureLoadQueue::instance()->getNumBusy() * 15;

	//see avg load times
	float avgTime = 0;
	int numSamples = 0;
	for(auto s : screenObjects){
		if(s->isTexLoaded()){
			avgTime += s->getLastLoadTime();
			numSamples++;
		}
	}

	if(numSamples > 0){
		ofDrawBitmapStringHighlight("avg loadTime: " + ofToString(avgTime / numSamples, 2) + " sec", 20, ofGetHeight() - 160);
	}

	#if CHECK_MEM_USE
	int dh = 120;
	memPlot->draw(0, ofGetHeight() - dh, ofGetWidth(), dh);
	#endif

	ofxTimeMeasurements::drawSmoothFpsClock( 100, ofGetHeight() - 100, 80);
}


void ofApp::keyPressed(int key){

	if(key == 'm') showComparison = !showComparison;
	if(showComparison && key == ' ') comparison.reload();

	if(key == 'w'){
		screenSetup.cycleToNextScreenMode();
	}

	if(key == 'r'){
		resetAll = true;
	}

}

void ofApp::exit() {

	comparison.exit();

	for (auto t : textureObjects) {
		if (t->isLoadingTextures()) {
			t->waitForThread();
		}
	}

}

//////// CALLBACKS //////////////////////////////////////

void ofApp::setupChanged(ofxScreenSetup::ScreenSetupArg &arg){
	ofLogNotice()	<< "ofxScreenSetup setup changed from " << screenSetup.stringForMode(arg.oldMode)
	<< " (" << arg.oldWidth << "x" << arg.oldHeight << ") "
	<< " to " << screenSetup.stringForMode(arg.newMode)
	<< " (" << arg.newWidth << "x" << arg.newHeight << ")";
}
