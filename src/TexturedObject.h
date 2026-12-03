//
//  TexturedObject.h
//  CollectionTable
//
//  Created by Oriol Ferrer Mesià on 06/11/14.
//
//

#ifndef __CollectionTable__TexturedObject__
#define __CollectionTable__TexturedObject__

#include "ofMain.h"
#include "TexturedObjectConfig.h"
#include "ofxProgressiveTextureLoad.h"
#include "ProgressiveTextureLoadQueue.h"
#include <array>
#include <limits>

#if __cplusplus>=201103L || defined(_MSC_VER)
#include <unordered_map>
#include <memory>
#else
#include <tr1/unordered_map>
using std::tr1::unordered_map;
#endif


enum TexturedObjectSize{

	/// ADD/MODIFY TO SPECIFY YOUR IMAGE SIZES BELOW;
	/// MUST START FROM 0
	TEXTURE_SMALL = 0,
	TEXTURE_MEDIUM,
	TEXTURE_LARGE,
	TEXTURE_ORIGINAL,

	//DO NOT EDIT BELOW THIS LINE!
	TEXTURE_OBJECT_NUM_SIZES,
	TEXTURE_OBJECT_UNKNOWN = -1
};


class TexturedObject{

	friend class TexturedObjectStats;
	friend class TexturedObjectGC;

public:

	TexturedObject();

	//TextureEvent definition
	struct TextureEventArg{
		bool 				loadedOk;
		TexturedObject * 	obj;
		ofTexture *			tex;
		TexturedObjectSize 	size;
		int 				textureIndex;
		std::string 				absolutePath;
		float 				elapsedTime;
		TextureEventArg(){
			tex = NULL;
			obj = NULL;
			elapsedTime = 0.0f;
		};
		TextureEventArg(bool ok, TexturedObject* o, ofTexture * tex_, TexturedObjectSize s, int index = 0){
			loadedOk = ok;
			obj = o;
			tex = tex_;
			size = s;
			textureIndex = index;
			elapsedTime = 0.0f;
		}
	};


	// SETUP ///////////////////////////////////////////////////////////////////////////////////

	/**
	 YOU MUST CALL THIS from your TexturedObject subclass object when you setup() it;
	 do so by calling TextureObject::setup(int, TexturedObjectSize);
	 Call setup on the app thread, where the texture stats registry is maintained.

		numTextures >> how many different textures does this object hold
		size/s >> for each texture, how many texture sizes are available (ie LOD)

	 **/
	
	void setup(int numTextures, TexturedObjectSize size);
	void setup(int numTextures, const std::vector<TexturedObjectSize>& sizes );
	bool isSetup(){return hasBeenSetup;}

	void update(float timeNow = ofGetElapsedTimef()); 	//arg should be ofGetElapsedTimef();
														//as ofGetElapsedTimef() is quite an expensive call
														//it's better if you made it once outside your for loop
														//ie float timeNow = ofGetElapsedTimef();
														//and feed the float into the update() method of all the
														//TexturedObjects inside your app... Otherwise there's a
														//ofGetElapsedTimef() call per object and that's a waste

	// SUBCLASSES MUST IMPLEMENT these methods /////////////////////////////////////////////////

	//this should report texture dimensions even if texture is not loaded.
	//It's your subclass's job to figure out those - you can either preload all assets at startup and store
	//their dimensions, or ideally the dimensions already come from the CMS - you just need to store them
	virtual ofVec2f getTextureDimensions(TexturedObjectSize s = TEXTURE_ORIGINAL, int index = 0) = 0;

	//This is where your subclass specifies where actual texture files are.
	virtual std::string getLocalTexturePath(TexturedObjectSize s = TEXTURE_ORIGINAL, int index = 0) = 0;


	// CONFIG //////////////////////////////////////////////////////////////////////////////////

	/**
	 Used when resizing original image to create mipmaps, can be:
	 CV_INTER_NN, CV_INTER_LINEAR, CV_INTER_CUBIC, CV_INTER_AREA
	 defaults to CV_INTER_CUBIC
	 **/

	void setResizeQuality(int resizeQ){ resizeQuality = resizeQ; }


	// TEXTURE COMMANDS ////////////////////////////////////////////////////////////////////////

	//Load a texture for this object
	//	texSize - what tex size to load
	// 	index - what texture index to load for that object.
	//	highPriority - will put the command at the beggining of the load queue
	//	withMipmaps - create mipmaps for this texture as you load it

	ofTexture* requestTexture(TexturedObjectSize s = TEXTURE_ORIGINAL,
							  int index = 0,
							  bool highPriority = false,
							  bool withMipmaps = true
							  );

	//call this when you dont need that texture anymore, and it will be unloaded
	// 	delay - works as a simple "cache", will unload after N seconds instead of immediatelly

	void releaseTexture(TexturedObjectSize s = TEXTURE_ORIGINAL,
						int index = 0,
						float delaySeconds = TexturedObjectConfig::one().getDefaultTextureUnloadDelay());


	// STATUS COMMANDS ///////////////////////////////////////////////////////////////////////////


	bool isLoading(TexturedObjectSize s = TEXTURE_ORIGINAL, int index = 0);
	bool isUnloading(TexturedObjectSize s = TEXTURE_ORIGINAL, int index = 0);

	bool isReadyToDraw(TexturedObjectSize s = TEXTURE_ORIGINAL, int index = 0);
	bool isFullyLoaded(TexturedObjectSize s = TEXTURE_ORIGINAL, int index = 0);
	bool isWaitingForCancelToFinish(TexturedObjectSize s = TEXTURE_ORIGINAL, int index = 0);

	bool isLoadingTextures(); //if ANY of the textures indexes / sizes of the object being "worked on"?


	// TEXTURE GETTERS ///////////////////////////////////////////////////////////////////////////

	//This is sligthly clever, it will give you the real tex* if the tex is loaded
	//or its ready to draw; but it will give you a "loading" tex* replacement if its
	//still loading, or a "error" tex* if there was a loading error,
	//or "canceled" tex if tex load was canceled

	ofTexture* getTexture(TexturedObjectSize s = TEXTURE_ORIGINAL, int index = 0);

	//Dumbed down version of the above, will give you
	//the same tex* (if the index & size are valid)
	//regardles of the tex being loaded or not
	//which means the returned texture might not be loaded, or mid loading,
	ofTexture* getRealTexture(TexturedObjectSize s = TEXTURE_ORIGINAL, int index = 0);

 	//How many textures does this object have (as specified on setup())

	int getNumTextures(){
		return imageCount;
	}

	int getRetainCount(TexturedObjectSize s = TEXTURE_ORIGINAL, int index = 0); //how many loads are on that textures
	int getTotalLoadCount(TexturedObjectSize s = TEXTURE_ORIGINAL, int index = 0); //how many times has been loaded since created
	bool gotErrorLoading(TexturedObjectSize s = TEXTURE_ORIGINAL, int index = 0);
	bool loadWasCanceled(TexturedObjectSize s = TEXTURE_ORIGINAL, int index = 0);
	std::string getInfo(TexturedObjectSize s, int index);


	// OBJECT DELETION ///////////////////////////////////////////////////////////////////////////
	// Some Rules to follow when destroying TexturedObjects:
	// 1 - don't ever call delete on a texturedObject - call object->deleteWithGC() instead.
	// 2 - after calling deleteWithGC(), the object can be destroyed at any time by the GC - so your pointer is invalid! Dont use it anymore!
	// 3 - implement deleteWithGC() in your subclass, delete all members that require so
	// 4 - call TexturedObject::deleteWithGC(); from your custom MyObject::deleteWithGC();
	// 0 - NEVER EVER EVER delete a TexturedObject directly, or you will get a crash if a thread is still loading it!
	virtual void deleteWithGC() = 0; // call this instead of delete!

	void waitForThread(long ms = -1);

	// PUBLIC OF EVENTS //////////////////////////////////////////////////////////////////////////

	ofEvent<TextureEventArg> textureLoaded; //completely loaded
	ofEvent<TextureEventArg> textureReadyToDraw; //not fully loaded, but drawable! tex->getWidht/height report correct values

	static std::string toString(TexturedObjectSize s);

protected:

	virtual ~TexturedObject(); //dont use this! use deleteWithGC();

private:


	enum TextureAction{
		LOAD_TEXTURE,
		UNLOAD_TEXTURE,
		UNKNOWN_COMMAND
	};

	enum TextureState{
		LOADING_TEXTURE,
		WAITING_FOR_CANCEL_TO_FINISH,
		IDLE,
	};

	struct TextureCommand{
		TextureAction action;
		bool withMipmaps;
		bool highPriority;
	};

	struct TextureUnit{
		TexturedObjectSize											size;
		int													index;
		std::vector<TextureCommand>								pendingCommands;
		std::vector<ofxProgressiveTextureLoad::ProgressiveTextureLoadEvent>		loaderResponses;
		std::vector<float>										scheduledUnloads;
		TextureState										state;
		ofxProgressiveTextureLoad*							loader;
		std::unique_ptr<ofTexture>								texture;
		int													loadCount;		//textures held by external objects
		int													totalLoadCount; //total tex loaded over time

		//might not need this below
		bool								fullyloaded;
		bool								errorLoading;
		bool								canceledLoad;
		bool								readyToDraw; // drawable, but not with all the resolution yet. will progressively get sharper
		TextureUnit(TexturedObjectSize size, int index)
		: size(size), index(index), texture(new ofTexture()){
			state = IDLE;
			loadCount = totalLoadCount = 0;
			loader = NULL;
			readyToDraw = fullyloaded = errorLoading = canceledLoad = false;
		}
	};

	void setupTextures(int numTextures, const TexturedObjectSize* sizes, size_t sizeCount);
	TextureUnit* findTextureUnit(TexturedObjectSize size, int index);

	// Each image uses the same slots, laid out consecutively in size order.
	std::array<int, TEXTURE_OBJECT_NUM_SIZES> sizeSlots{};
	size_t sizesPerImage = 0;
	int imageCount = 0;
	std::vector<TextureUnit> textures;

	// The texture units stay in place after setup, so callbacks can look them up directly.
	std::unordered_map<ofTexture*, TextureUnit*> textureUnitsByPointer;

	//texture loader callbacks
	void textureDidLoad(ofxProgressiveTextureLoad::ProgressiveTextureLoadEvent &e);
	void textureIsReadyToDraw(ofxProgressiveTextureLoad::ProgressiveTextureLoadEvent &e);

	//return true if you should add your action to queue, false if not.
	bool resolveQueueRedundancies(TextureUnit& texUnit, TextureAction myAction);

	void setFlags(TextureUnit& texUnit, bool loaded, bool readytoDraw, bool error, bool canceled);

	struct DelayedTexUnloadInfo{
		TexturedObjectSize size;
		int textureIndex;
		float time;
	};

	bool hasBeenSetup;
	// Skip the texture walk until a command/response arrives or an unload is due.
	bool updateNeeded = false;
	float nextScheduledUnload = std::numeric_limits<float>::infinity();

	ofxProgressiveTextureLoad* addToLoadQueue( ofTexture* tex, bool mipmap, bool highPriority, const std::string& path);

	ofTexture* getLoadingTexture();

	void checkLoadCount(TextureUnit & u);

	// ############################################################

	void loadTexture(TextureCommand c, TextureUnit & texUnit);
	//returns tex* where your tex will be loaded into,
	//so you can tell when you get a notification
	//(which also gives you the same pointer)
	//if that notification refers to the texture you expect
	//or if it's for someone else (in which case you should ignore)

	void unloadTexture(TextureCommand c, TextureUnit & texUnit);

	//those are covering the notifications that would have been lost otherwise
	//bc they are "eaten up" by queue redundancies (ie "load + unload + load" = "load")
	std::vector<TextureEventArg> pendingLoadEventNotifications;
	std::vector<TextureEventArg> pendingReadyToDrawEventNotifications;

	int resizeQuality;
	float timeGCwasRequested = -1;

};

#endif /* defined(__CollectionTable__TexturedObject__) */

