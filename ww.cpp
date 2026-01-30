/*
   Copyright (c) 2004 Andrew Walrond

   Permission is hereby granted, free of charge, to any person obtaining a copy of this software
   and associated documentation files (the "Software"), to deal in the Software without restriction,
   including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense,
   and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so,
   subject to the following conditions:

   The above copyright notice and this permission notice shall be included in all copies or substantial
   portions of the Software.

   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT
   LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
   IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
   WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
   SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
   */

#include <sys/stat.h>
#include <dirent.h>
#include "libcore/core.hpp"
#include "libcore/daemon.hpp"
#include "libcore/thread.hpp"
#include "libcore/socket.hpp"
#include "libcore/jobmanager.hpp"
#include "libcore/eventmanager.hpp"
#include "libcore/clock.hpp"
#include "libcore/crypt.hpp"
#include "libcore/mmap.hpp"
#include "libcore/mutex.hpp"

using namespace std;
using namespace core;

const ui32 MAX_TAG_LENGTH = 256;
const ui16 DEFAULT_PORT   = 49000;

const ui8 MODE_USER      = 11;
const ui8 MODE_REFERRAL  = 22;
const ui8 MODE_REQUEST   = 33;
const ui8 MODE_ALIAS     = 44;
const ui8 MODE_RESOLVE   = 55;
const ui8 MODE_DIRECTORY = 66;
const ui8 MODE_MIRROR    = 77;
const ui8 MODE_NAME      = 88;

const ui32 NOTIFICATION_PERIOD = 24*Time::Hour;

#define URI_CHARSET "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.+#~@"

int sVerbosity = 1;
string sCache;
int sMaxStreams = 10;
int sMaxClients = 100;
ui32 sBlockSize = 30*KILOBYTES;
bool sbTemporaryCache = false;
Clock sClock;
string sLocal,sTarget,sProxy;

//////////////////////////////////////////////////////////////////////////////////
// ww://address:port/hash-label/alias
namespace Tag {
    //////////////////////////////////////////////////////////////////////////////////
    string create(const string& _Address,const Digest& _Digest,const string& _Label) {
	string s = _Address + string("/") + _Digest.str();
	if (_Label.size() > 0) s += string("-") + _Label;
	return s;
    }
    //////////////////////////////////////////////////////////////////////////////////
    string validate(string _Stag) {
	if (_Stag.size() > MAX_TAG_LENGTH) throw rte(string("Illegal tag: Too long : ")+_Stag);
	string::size_type _Slash = _Stag.find('/');
	if (_Slash == 0 || _Slash == string::npos) throw rte(string("Illegal tag: No slash : ")+_Stag);
	string _Address = _Stag.substr(0,_Slash);
	IA _Ia(_Address);
	if (!_Ia or _Ia.port()==0) throw rte(string("Illegal tag: Can't resolve address : ")+_Stag);
	if (_Slash+1 >= _Stag.size()) throw rte(string("Illegal tag: No hash or alias : ")+_Stag);
	if (_Stag[_Slash+1] != '/') {
	    string _Tmp = _Stag.substr(_Slash+1);
	    string::size_type _Hyphen = _Tmp.find('-');
	    Digest digest(_Tmp.substr(0,_Hyphen));
	    if (_Hyphen+1==_Tmp.size() or
		    _Tmp.substr(_Hyphen+1).find_first_not_of(URI_CHARSET)!=string::npos)
		throw rte(string("Illegal tag: Illegal label : ")+_Stag);
	} else {
	    if (_Slash+2==_Stag.size()) throw rte(string("Illegal tag: No hash or alias : ")+_Stag);
	    string _Alias = _Stag.substr(_Slash+2);
	    if (_Alias.find_first_not_of(URI_CHARSET)!=string::npos)
		throw rte(string("Illegal tag: Illegal alias : ")+_Stag);
	    _Stag.resize(MAX_TAG_LENGTH);
	    Socket s(Socket::TCP);
	    s.set_reusable().connect(_Ia).set_nonblocking();
	    s << timeout(10*Time::Second) << MODE_RESOLVE << _Alias >> _Stag;
	    if (_Stag.empty()) throw rte(string("Couldn't resolve alias : ")+_Alias);
	    Tag::validate(_Stag);				 
	}
	return _Stag;
    }
    //////////////////////////////////////////////////////////////////////////////////
    string address(const string& _Stag) {
	string::size_type _Slash = _Stag.find('/');
	return (_Stag.substr(0,_Slash));
    }
    //////////////////////////////////////////////////////////////////////////////////
    string hash(const string& _Stag) {
	string::size_type _Slash = _Stag.find('/');
	string::size_type _Hyphen = _Stag.find('-',_Slash);
	return (_Stag.substr(_Slash+1,_Hyphen-_Slash-1));
    }
    //////////////////////////////////////////////////////////////////////////////////
    string label(const string& _Stag) {
	string::size_type _Slash = _Stag.find('/');
	string::size_type _Hyphen = _Stag.find('-',_Slash);
	return (_Hyphen != string::npos ? _Stag.substr(_Hyphen+1) : string(""));
    }
}

//////////////////////////////////////////////////////////////////////////////////
//friends of Server class, used before its definition
void local_refresh(const class Object* pObject);
void remove(const IA& _ServerAddress);
void refresh(const IA& _Sender, const string& _Stag);

//////////////////////////////////////////////////////////////////////////////////
class Notifier : public Task {
    static Thread* smpThread;
    set<IA> mServers;
    Descriptor mIn,mOut; //Pipe in/out
    //////////////////////////////////////////////////////////////////////////////////
    Task::EExitCode Notifier::execute() {
	try {
	    Socket _Skt(Socket::UDP);
	    _Skt.set_reusable().bind(IA(sLocal));

	    while (is_running()) {
		try {
		    si32 _Timeout = Time::Second;
		    DescriptorGroup dg;
		    dg.add(DescriptorGroup::Readable,_Skt);
		    dg.add(DescriptorGroup::Readable,mIn);
		    dg.select(_Timeout);
		    while (Descriptor d = dg.get(DescriptorGroup::Readable)) {
			if (d == mIn) {
			    ui32 _Size;
			    if (read(mIn.get(),&_Size,sizeof(_Size)) != sizeof(_Size)) throw rte("Reading from notifier pipe failed");
			    char _Stag[_Size+1]; _Stag[_Size]=0;
			    if (read(mIn.get(),_Stag,_Size) != (int)_Size) throw rte("Reading from notifier pipe failed");
			    IA ia = IA(Tag::address(_Stag));
			    if (sVerbosity>1) log_info(string("Sending notification of ")+string(_Stag)+string(" to ")+ia.str());
			    _Skt.sbsend(_Stag,_Size,&ia);
			} else {
			    IA ia;
			    char _Stag[MAX_TAG_LENGTH+1];
			    int _Size = _Skt.receive(_Stag,MAX_TAG_LENGTH,&ia);
			    _Stag[_Size]=0;
			    if (!ia) throw rte("Received invalid notification address");
			    else if (_Size == 0) remove(ia); //Disconnection notice
			    else refresh(ia,_Stag);
			}
		    }
		}
		catch(const DescriptorExTimeout& ex) { }
		catch(const rte& ex) { if (sVerbosity>1) log_warning(string("Notifier caught ")+ex.what()); }
	    }
	    //Send disconnection notices to all servers we have previously notified
	    for (set<IA>::iterator i = mServers.begin(); i != mServers.end(); i++) {
		if (sVerbosity>1) log_info(string("Sending disconnection notice to ")+i->str());
		_Skt.sbsend(NULL,0,&(*i));
	    }
	}
	catch(const exception& ex) {
	    log_error(string("Notifier caught unexpected exception: ")+ex.what());
	    throw ex;
	}
	return Task::DeleteMe;
    }
    public:
    //////////////////////////////////////////////////////////////////////////////////
    Notifier() {
	int _Fds[2];
	if (::pipe(_Fds) != 0) throw rte("Notifier pipe creation failed");
	mIn.set(_Fds[0]);
	mOut.set(_Fds[1]);
    }
    //////////////////////////////////////////////////////////////////////////////////
    static void initialise() { 
	//Don't bother with notifier if we are on loopback address
	if (IA(sLocal).ip_string() != "127.0.0.1")
	    (smpThread = new Thread())->allocate_task(new Notifier());
    }
    //////////////////////////////////////////////////////////////////////////////////
    static void release() {
	if (smpThread) {
	    smpThread->stop_task();
	    delete smpThread;
	}
    }
    //////////////////////////////////////////////////////////////////////////////////
    static void send(const string* pStag) {
	if (smpThread) {
	    IA ia(Tag::address(*pStag));
	    if (ia != IA(sTarget)) {
		Notifier* pNotifier = static_cast<Notifier*>(smpThread->lock_task());
		ui32 _Length = pStag->size();
		int _Written = write(pNotifier->mOut.get(),&_Length,sizeof(_Length));
		_Written += write(pNotifier->mOut.get(),pStag->c_str(),_Length);
		pNotifier->mServers.insert(ia);
		smpThread->unlock_task();
		if (_Written != int(sizeof(_Length)+_Length)) throw rte("Writing to notifier pipe failed");
	    }
	}
    }
};
Thread* Notifier::smpThread = 0;

//////////////////////////////////////////////////////////////////////////////////
class Object : public Event
{
    protected:
	static EventManager* smpManager;
	static Mutex smMutex;
	static map<string,Object*> smObjects;
	const string* mpStag;
	IA mSupplier; //Valid supplier means block UNAVAILABLE
	si64 mRetryInterval;
	//////////////////////////////////////////////////////////////////////////////////
	Object(const string& _Stag, const IA& _Supplier)
	    : Event(Event::DeleteMe),mSupplier(_Supplier),mRetryInterval(Time::Second)
	    {
		smMutex.lock();
		smObjects[_Stag]=this;
		mpStag = &(smObjects.find(_Stag)->first);
		smMutex.unlock();
	    }
	//////////////////////////////////////////////////////////////////////////////////
	virtual Object::~Object() {}
	//////////////////////////////////////////////////////////////////////////////////
	void Object::schedule() { smpManager->schedule_relative(this,0); }
	//////////////////////////////////////////////////////////////////////////////////
	Event::EExitCode execute()
	{
	    try {
		//Always try loading from cache first as a mirror or request might craete object before cache is loaded
		if (mSupplier) try {
		    load();
		    smMutex.lock(); mSupplier = IA(); smMutex.unlock();  //Invalid supplier indicates block AVAILABLE
		    if (sVerbosity>1) log_info(string("Loaded cache object ")+*mpStag);
		} catch(const rte& ex) {
		    if (mSupplier == IA(sLocal)) {
			mRetryInterval = Time::Day;
			if (sVerbosity>0) log_error(string("Error loading cache file ")+*mpStag+string(" : ")+ex.what());
		    } else try {
			IA _Supplier = mSupplier;
			if (mSupplier == IA(Tag::address(*mpStag)) and (sProxy.empty() or mSupplier != IA(sProxy))) {
			    if (sVerbosity>1) log_info(string("Requesting referral for ")+*mpStag+string(" from ")+mSupplier.str());
			    Socket _Skt(Socket::TCP);
			    _Skt.set_reusable().connect(mSupplier).set_nonblocking().timeout(10*Time::Second);							 
			    _Skt << MODE_REFERRAL << *mpStag >> timeout(10*Time::Second) >> _Supplier;
			    if (!_Supplier) throw rte(string("Got invalid referral from ")+mSupplier.str());
			}
			if (sVerbosity>1) log_info(string("Requesting ")+*mpStag+string(" from ")+_Supplier.str());
			Socket _Skt(Socket::TCP);
			_Skt.set_reusable().connect(_Supplier).set_nonblocking().timeout(10*Time::Second);
			_Skt << MODE_REQUEST << *mpStag;
			receive(_Skt);
			if (sVerbosity>1) log_info(string("Got ")+*mpStag+string(" from ")+_Supplier.str());
			smMutex.lock(); mSupplier = IA(); smMutex.unlock();  //Invalid supplier indicates block AVAILABLE
		    } catch (const rte& ex) {
			mRetryInterval += Time::Second;
			if (sVerbosity>1) log_warning(string("Failed to get ")+*mpStag+string(" '")+ex.what()+string("' Retrying in ")+String(mRetryInterval/1000)+string("s"));
		    } catch (const exception& ex) {
			log_error(string("Object.execute() caught error: ")+ex.what());
			throw ex;
		    }
		}

		if (!mSupplier) {
		    local_refresh(this);
		    if (Tag::address(*mpStag) != sLocal) Notifier::send(mpStag);
		    smpManager->schedule_relative(this,NOTIFICATION_PERIOD);
		} else smpManager->schedule_relative(this,mRetryInterval);
	    }
	    catch(const exception& ex) {
		log_error(string("Object.execute() caught unexpected exception ")+ex.what());
		throw ex;
	    }

	    return Event::KeepMe;
	}
	virtual void load()=0;
	virtual void receive(Socket& _Skt)=0;
    public:
	virtual void send(Socket& _Skt) const =0;
	static void initialise() { smpManager = new EventManager(sClock,sMaxStreams); }
	static void release() { delete smpManager; }
	//////////////////////////////////////////////////////////////////////////////////
	static const Object* Lookup(const string& _Stag) {
	    const Object* pObject = NULL;
	    smMutex.lock();
	    map<string,Object*>::const_iterator i = smObjects.find(_Stag);
	    if (i != smObjects.end()) pObject=i->second;
	    smMutex.unlock();
	    return pObject;
	}
	//////////////////////////////////////////////////////////////////////////////////
	bool available() const {
	    smMutex.lock();
	    bool res = !static_cast<bool>(mSupplier);
	    smMutex.unlock();
	    return res;
	}
	//////////////////////////////////////////////////////////////////////////////////
	static const Object* available(const string& _Stag) {
	    const Object* pObject = Lookup(_Stag);
	    return (pObject and pObject->available() ? pObject : NULL);
	}
	//////////////////////////////////////////////////////////////////////////////////
	static void directory(vector<string>& _Directory) {
	    smMutex.lock();
	    for (map<string,Object*>::const_iterator i = smObjects.begin(); i!=smObjects.end(); i++)
		if (Tag::address(i->first)==sLocal and i->second->available())
		    _Directory.push_back(i->first);
	    smMutex.unlock();
	}
	//////////////////////////////////////////////////////////////////////////////////
	static void fetch(const string& _Stag,const IA _Supplier);
};
EventManager* Object::smpManager=NULL;
Mutex Object::smMutex;
map<string,Object*> Object::smObjects;

//////////////////////////////////////////////////////////////////////////////////
class Block : public Object
{
    friend class Object;
    ui32 mSize;
    //////////////////////////////////////////////////////////////////////////////////
    Block(const string& _Stag, const IA& _Supplier) : Object(_Stag,_Supplier) { schedule(); }
    //////////////////////////////////////////////////////////////////////////////////
    void load() {
	struct stat st;
	if (stat((sCache+*mpStag).c_str(),&st) != 0) throw rte("stat() failed ");
	mSize = st.st_size;
	if (smbVerifyCache and !sbTemporaryCache) {
	    MemoryMap mm(sCache+*mpStag,0,mSize,MemoryMap::Read|MemoryMap::Shared);
	    if (Tag::hash(*mpStag) != Digest(mm.ptr(),mSize).str()) {
		unlink((sCache+*mpStag).c_str());
		throw rte("Corrupt file");
	    }
	}
    }
    //////////////////////////////////////////////////////////////////////////////////
    void receive(Socket& _Skt) {
	_Skt >> timeout(10*Time::Second) >> mSize;
	if (mSize == 0 || mSize > 1*MEGABYTES)
	    throw rte(string("Illegal block size ")+String(mSize)+string(" from ")+_Skt.remote_ia().str());
	mkdir((sCache+Tag::address(*mpStag)).c_str(),S_IRWXU|S_IRWXG|S_IROTH|S_IXOTH);
	try {
	    ofstream os((sCache+*mpStag).c_str());
	    os.exceptions(ios_base::failbit|ios_base::badbit);
	    for (ui32 i=0; os && i<mSize; i++) os.put(' ');
	} catch(const exception& ex) { 
	    unlink((sCache+*mpStag).c_str());
	    throw rte(string("Block.receive() caught io error while growing file ")+*mpStag+string(" size ")+String(mSize)); 
	}
	MemoryMap mm(sCache+*mpStag,0,mSize,MemoryMap::Read|MemoryMap::Write|MemoryMap::Shared);
	_Skt >> timeout((60+mSize/1000)*Time::Second); //1min + 1k/s
	_Skt.snbreceive(mm.ptr(),mSize);
	if (Tag::hash(*mpStag) != Digest(mm.ptr(),mSize).str()) {
	    throw rte(string("Received Corrupt block from ")+_Skt.remote_ia().str());
	    unlink((sCache+*mpStag).c_str());
	}
    }
    public:
    static bool smbVerifyCache;
    //////////////////////////////////////////////////////////////////////////////////
    void send(Socket& _Skt) const {
	_Skt << timeout(10*Time::Second) << mSize;
	utime((sCache+*mpStag).c_str(),NULL);
	MemoryMap mm(sCache+*mpStag,0,mSize,MemoryMap::Read|MemoryMap::Shared);
	_Skt << timeout((60+mSize/1000)*Time::Second); //1min + 1k/s
	_Skt.snbsend(mm.ptr(),mSize);
    }
    //////////////////////////////////////////////////////////////////////////////////
    ui32 size() const { return mSize; }
};
bool Block::smbVerifyCache = false;

//////////////////////////////////////////////////////////////////////////////////
class File : public Object
{
    friend class Object;
    vector<Digest> mBlockDigests;
    //////////////////////////////////////////////////////////////////////////////////
    File(const string& _Stag,const IA& _Supplier = IA()) : Object(_Stag,_Supplier) { schedule(); }
    //////////////////////////////////////////////////////////////////////////////////
    void load() {
	mBlockDigests.clear();
	ifstream is((sCache+*mpStag).c_str());
	if (is) try {
	    is.exceptions(ios_base::failbit|ios_base::badbit);
	    while (true) { Digest digest; is >> digest; mBlockDigests.push_back(digest); }
	} catch (const exception& ex) { 
	    if (is.bad()) {
		unlink((sCache+*mpStag).c_str());
		throw rte(ex.what());
	    }
	}
	else throw rte("Can't open cache file");
    }
    //////////////////////////////////////////////////////////////////////////////////
    void receive(Socket& _Skt) {
	ui32 _Numblks;
	_Skt >> timeout(5*Time::Minute) >> _Numblks;
	mBlockDigests.clear();
	while (_Numblks--) {
	    Digest _Digest; _Skt >> _Digest; mBlockDigests.push_back(_Digest);
	    fetch(Tag::create(Tag::address(*mpStag),_Digest,""),mSupplier);
	}
	mkdir((sCache+Tag::address(*mpStag)).c_str(),S_IRWXU|S_IRWXG|S_IROTH|S_IXOTH);
	try {
	    ofstream os((sCache+*mpStag).c_str());
	    os.exceptions(ios_base::failbit|ios_base::badbit);
	    for (vector<Digest>::const_iterator i = mBlockDigests.begin(); i != mBlockDigests.end(); i++)
		os << *i << endl;
	} catch(const exception& ex) { throw rte(string("File.receive() caught io error while writing file ")+*mpStag); }
    }
    public:
    //////////////////////////////////////////////////////////////////////////////////
    void send(Socket& _Skt) const {
	utime((sCache+*mpStag).c_str(),NULL);
	_Skt << timeout(5*Time::Minute);
	_Skt << (ui32) mBlockDigests.size();
	for (vector<Digest>::const_iterator i = mBlockDigests.begin(); i != mBlockDigests.end(); i++)
	    _Skt << *i;
    }
    //////////////////////////////////////////////////////////////////////////////////
    void extract(string _Alias) const {
	ofstream os(Tag::label(*mpStag).c_str());
	if (!os) throw rte(string("Extract: Couldn't open ")+Tag::label(*mpStag));
	Digestor _FileDigestor;
	for (vector<Digest>::const_iterator i = mBlockDigests.begin(); i != mBlockDigests.end(); i++) {
	    string _Stag = Tag::create(Tag::address(*mpStag),*i,"");
	    const Block* pBlk = dynamic_cast<const Block*>(available(_Stag));
	    if (pBlk==NULL) throw rte(string("Extract: Block unavailable: ")+_Stag);
	    MemoryMap mm(sCache+_Stag,0,pBlk->size());
	    _FileDigestor.feed(mm.ptr(),pBlk->size());
	    os.write((char*) mm.ptr(),pBlk->size());
	}
	if (Tag::hash(*mpStag) != _FileDigestor.extract().str())
	    throw rte(string("Extracted file digest is incorrect: ")+Tag::label(*mpStag));
	if (_Alias.size()) {
	    unlink(_Alias.c_str());
	    if (symlink(Tag::label(*mpStag).c_str(),_Alias.c_str()) != 0)
		throw rte(string("Failed to create symlink ")+_Alias+string(" -> ")+Tag::label(*mpStag));
	}
    }
    //////////////////////////////////////////////////////////////////////////////////
    void block_tags(set<string>& _BlockTags) const {
	for (vector<Digest>::const_iterator i = mBlockDigests.begin(); i != mBlockDigests.end(); i++)
	    _BlockTags.insert(Tag::create(Tag::address(*mpStag),*i,""));
    }
};

//////////////////////////////////////////////////////////////////////////////////
void Object::fetch(const string& _Stag,const IA _Supplier) {
    smMutex.lock();
    if (Lookup(_Stag)==NULL)
	if (Tag::label(_Stag) != "") new File(_Stag,_Supplier); else new Block(_Stag,_Supplier);
    smMutex.unlock();
}

//////////////////////////////////////////////////////////////////////////////////
class Server : protected Job
{
    static JobManager* smpManager;
    static Mutex smMutex;
    static list<Server*> smChecking;
    static list<Server*> smActive;
    static map<IA,si64> smIgnore;
    static Server* smpLocalServer;
    IA mIA;
    map<const Object*,si64> mObjects; //object, last notification time
    //////////////////////////////////////////////////////////////////////////////////
    Server(const IA& ia) : Job(Job::DeleteMe),mIA(ia) {}
    //////////////////////////////////////////////////////////////////////////////////
    Job::EExitCode Server::execute(Task* pTask) {
	try {
	    Socket s(Socket::TCP); s.set_reusable().connect(mIA);
	    //OK! Keep server and add to active list (unless it's been removed while we were checking)
	    smMutex.lock();
	    list<Server*>::iterator i = find(smChecking.begin(),smChecking.end(),this);
	    if (i != smChecking.end()) {
		smChecking.erase(i);
		smActive.push_front(this);
	    }
	    smMutex.unlock();
	    if (sVerbosity>1) log_info(string("New server verified: ")+mIA.str());
	    return Job::KeepMe;
	}
	catch(const rte& ex) {
	    smMutex.lock();
	    list<Server*>::iterator i = find(smChecking.begin(),smChecking.end(),this);
	    if (i != smChecking.end()) smChecking.erase(i);
	    smIgnore[mIA] = Clock::system_time() + Time::Hour; //Ignore for 1 hour
	    smMutex.unlock();
	    if (sVerbosity>1) log_warning(string("New server did not respond. Ignoring for 1 hour: ")+mIA.str());
	    return Job::DeleteMe;
	}
	catch(const exception& ex) {
	    log_error(string("Server.execute() caught unexpected exception ")+ex.what());
	    throw ex;
	}
    }
    public:
    //////////////////////////////////////////////////////////////////////////////////
    static void initialise() {
	smpManager = new JobManager(0,10);
	smpLocalServer = new Server(IA(sLocal));
	smActive.push_back(smpLocalServer); //Make local server active immediately
    }
    //////////////////////////////////////////////////////////////////////////////////
    static void release() {
	delete smpManager;
	for (list<Server*>::iterator i = smActive.begin(); i != smActive.end(); i++)
	    delete (*i);
    }
    //////////////////////////////////////////////////////////////////////////////////
    friend void local_refresh(const Object* pObject) {
	smMutex.lock();
	smpLocalServer->mObjects[pObject] = Clock::system_time() + Time::Day;
	smMutex.unlock();
    }
    //////////////////////////////////////////////////////////////////////////////////
    friend void refresh(const IA& _Sender, const string& _Stag)
    {
	//See if we are ignoring this server
	bool bIgnore=false;
	smMutex.lock();
	map<IA,si64>::iterator i = smIgnore.find(_Sender);
	if (i != smIgnore.end())
	    if (i->second > Clock::system_time()) {
		bIgnore = true;
		if (sVerbosity>1) log_info(string("Ignoring notification from rejected server ")+_Sender.str());
	    }
	    else {
		smIgnore.erase(i);
		if (sVerbosity>1) log_info(string("No longer ignoring ")+_Sender.str());
	    }
	smMutex.unlock();

	if (!bIgnore) {
	    if (const Object* pObject = Object::Lookup(_Stag)) {
		Server* pServer = NULL;

		smMutex.lock();
		//Search the server in checking and active server lists
		for (list<Server*>::iterator i = smActive.begin(); pServer==NULL && i != smActive.end(); i++)
		    if ((*i)->mIA == _Sender) pServer = *i;
		for (list<Server*>::iterator i = smChecking.begin(); pServer==NULL && i != smChecking.end(); i++)
		    if ((*i)->mIA == _Sender) pServer = *i;
		//If still not found, create a new server job
		if (pServer == NULL) {
		    pServer = new Server(_Sender);
		    smChecking.push_back(pServer);
		    smpManager->submit(pServer);
		    if (sVerbosity>1) log_info(string("Adding new server to checking list: ")+_Sender.str());
		}
		pServer->mObjects[pObject] = Clock::system_time() + NOTIFICATION_PERIOD + Time::Hour;
		smMutex.unlock();

		if (sVerbosity>1) log_info(string("Accepted notification of ")+_Stag+string(" from ")+_Sender.str());
	    }
	    else if (sVerbosity>0)
		log_info(string("Notification of unknown block ")+_Stag+string(" received from ")+_Sender.str());
	}
    }
    //////////////////////////////////////////////////////////////////////////////////
    static IA next_holder(const Object* pObject) {
	smMutex.lock();
	for (list<Server*>::iterator i = smActive.begin(); i != smActive.end(); i++) {
	    map<const Object*,si64>::iterator j = (*i)->mObjects.find(pObject);
	    if (j != (*i)->mObjects.end()) {
		if (Clock::system_time() < j->second) {
		    Server* pServer = *i;
		    smActive.erase(i);
		    smActive.push_back(pServer);
		    smMutex.unlock();
		    return (pServer->mIA);
		} else
		    (*i)->mObjects.erase(j);
	    }
	}
	smMutex.unlock();
	return IA(); //Return an invalid IA
    }
    //////////////////////////////////////////////////////////////////////////////////
    friend void remove(const IA& _ServerIA) {
	smMutex.lock();
	Server* pServer = NULL;
	//Search the server in checking and active server lists
	for (list<Server*>::iterator i = smActive.begin(); pServer==NULL && i != smActive.end(); i++)
	    if ((*i)->mIA == _ServerIA) pServer = *i;
	for (list<Server*>::iterator i = smChecking.begin(); pServer==NULL && i != smChecking.end(); i++)
	    if ((*i)->mIA == _ServerIA) pServer = *i;
	if (pServer) {
	    if (sVerbosity>1) log_info(string("Processed disconnection notice from ")+_ServerIA.str());
	    pServer->mObjects.clear();
	} else if (sVerbosity>0)
	    log_info(string("Discarded disconnection notice from unknown server ")+_ServerIA.str());
	smMutex.unlock();
    }
};

JobManager* Server::smpManager;
Mutex Server::smMutex;
list<Server*> Server::smChecking;
list<Server*> Server::smActive;
map<IA,si64> Server::smIgnore;
Server* Server::smpLocalServer;

//////////////////////////////////////////////////////////////////////////////////
class Mirror : public Event
{
    protected:
	static EventManager* smpManager;
	static Mutex smMutex;
	static map<IA,Mirror*> smMirrors;
	IA mIAddress;
	si64 mUpdateInterval;
	//////////////////////////////////////////////////////////////////////////////////
	Mirror(const IA& _IAddress, int _UpdateInterval) : Event(Event::DeleteMe) {
	    mIAddress = _IAddress;
	    mUpdateInterval = _UpdateInterval;
	    smpManager->schedule_relative(this,0);
	}
	//////////////////////////////////////////////////////////////////////////////////
	Event::EExitCode execute()
	{
	    smMutex.lock(); ui32 _UpdateInterval = mUpdateInterval; smMutex.unlock();
	    if (_UpdateInterval>0) {
		if (sVerbosity>0) log_info(string("Mirroring ")+mIAddress.str()+string(" (Interval ")+String(_UpdateInterval/1000)+string("s)"));
		try {
		    Socket _Skt(Socket::TCP); _Skt.set_reusable().connect(mIAddress).set_nonblocking();
		    _Skt << timeout(10*Time::Second) << MODE_DIRECTORY;
		    while (true) {
			string _Stag(MAX_TAG_LENGTH,' '); _Skt >> timeout(10*Time::Second) >> _Stag;
			_Stag = Tag::validate(_Stag);
			Object::fetch(_Stag,IA(Tag::address(_Stag)));
		    }
		} catch(const rte& ex) { if (sVerbosity>0) log_info(string("Mirror completes: ")+ex.what()); }
		smpManager->schedule_relative(this,_UpdateInterval);
		return Event::KeepMe;
	    } else {
		smMutex.lock();
		smMirrors.erase(mIAddress);
		smMutex.unlock();
		return Event::DeleteMe;
	    }
	}
    public:
	static void initialise() {
	    smpManager = new EventManager(sClock,1);
	    ifstream is((sCache+string("mirror")).c_str());
	    try {
		is.exceptions(ios_base::failbit|ios_base::badbit);
		while (true) {
		    string _Address; ui32 _UpdateInterval; is >> _Address >> _UpdateInterval;
		    if (sVerbosity>1) log_info(string("Loaded mirror ")+_Address+" : "+String(_UpdateInterval));
		    mirror(_Address,_UpdateInterval);
		}
	    } catch (const exception& ex) { if (is.bad()) throw rte("Error loading mirror"); }
	}
	static void release() {
	    try {
		ofstream os((sCache+string("mirror")).c_str());
		os.exceptions(ios_base::failbit|ios_base::badbit);
		for (map<IA,Mirror*>::iterator i = smMirrors.begin(); i != smMirrors.end(); i++)
		    os << i->first.str() << " " << i->second->mUpdateInterval << endl;
	    } catch(const exception& ex) { throw rte("Error writing mirror"); }
	    delete smpManager;
	}
	//////////////////////////////////////////////////////////////////////////////////
	static void mirror(const string& _Address,ui32 _UpdateInterval) {
	    IA ia(_Address);
	    if (!ia or ia.port()==0) throw rte(string("Illegal mirror address ")+_Address);
	    smMutex.lock();
	    if (_UpdateInterval>0) {
		if (smMirrors.find(ia) == smMirrors.end())
		    smMirrors[ia] = new Mirror(ia,_UpdateInterval);
		else
		    smMirrors[ia]->mUpdateInterval = _UpdateInterval;
	    } else {
		if (smMirrors.find(ia) != smMirrors.end())
		    smMirrors[ia]->mUpdateInterval = _UpdateInterval;
		if (sVerbosity>0) log_info(string("No longer mirroring ")+ia.str()+string(" due to request from user"));
	    }
	    smMutex.unlock();
	}
};
EventManager* Mirror::smpManager=NULL;
Mutex Mirror::smMutex;
map<IA,Mirror*> Mirror::smMirrors;

//////////////////////////////////////////////////////////////////////////////////
class Handler : public Job
{
    static JobManager* smpManager;
    static Mutex smAliasMutex;
    static map<string,string> smAliases;
    Socket mSkt;
    //////////////////////////////////////////////////////////////////////////////////
    Handler(Socket _ClientSkt) : Job(Job::DeleteMe),mSkt(_ClientSkt) {}
    //////////////////////////////////////////////////////////////////////////////////
    EExitCode Handler::execute(Task* pTask) {
	try {
	    ui8 _Mode;
	    mSkt >> set_nonblocking() >> timeout(5*Time::Second) >> _Mode;
	    if      (_Mode == MODE_USER)       user(pTask);
	    else if (_Mode == MODE_REFERRAL)   referral();
	    else if (_Mode == MODE_REQUEST)    request();
	    else if (_Mode == MODE_ALIAS)      alias();
	    else if (_Mode == MODE_RESOLVE)    resolve();
	    else if (_Mode == MODE_DIRECTORY)  directory(pTask);
	    else if (_Mode == MODE_MIRROR)     mirror();
	    else if (_Mode == MODE_NAME)       name();
	    else throw rte("Invalid mode");
	}
	catch(const DescriptorEx& ex) { if (sVerbosity>1) log_info(string("Handler: ")+ex.what()); }
	catch(const rte& ex) { if (sVerbosity>0) log_warning(string("Handler: ")+ex.what()); }
	catch(const exception& ex) {
	    log_error(string("Handler caught unexpected exception: ")+ex.what());
	    throw ex;
	}

	mSkt.close();
	return Job::DeleteMe;
    }
    //////////////////////////////////////////////////////////////////////////////////
    bool is_user() {
	vector<IS>::const_iterator i;
	for (i = smUsers.begin(); i != smUsers.end() && !i->contains(mSkt.remote_ia()); i++);
	return (i != smUsers.end());
    }
    //////////////////////////////////////////////////////////////////////////////////
    void user(Task* pTask) {
	if (!is_user()) throw rte(string("Denied access to unknown user")+mSkt.remote_ia().str());
	string _User(21,' '); ui32 _TotalTags; mSkt >> timeout(Time::Minute) >> _User >> _TotalTags;
	set<string> _Stags;
	for (ui32 i=0; i<_TotalTags; i++) {
	    string _Stag(MAX_TAG_LENGTH,' '); mSkt >> timeout(10*Time::Second) >> _Stag;
	    Tag::validate(_Stag);
	    _Stags.insert(_Stag);
	}
	for (set<string>::iterator i = _Stags.begin(); i != _Stags.end(); i++)
	    if (Tag::address(*i) == sLocal)
		Object::fetch(*i,_User);
	    else
		Object::fetch(*i,sProxy.empty() ? IA(Tag::address(*i)) : IA(sProxy));

	mSkt << timeout(10*Time::Second) << ui32(_Stags.size());
	while (pTask->is_running() && !_Stags.empty())
	    for (set<string>::iterator i = _Stags.begin(); i != _Stags.end();) {
		set<string>::iterator j = i++;
		if (const Object* pObject = Object::available(*j)) {
		    _Stags.erase(j);
		    if (const File* pFile = dynamic_cast<const File*>(pObject)) pFile->block_tags(_Stags);
		    mSkt << timeout(10*Time::Second) << ui32(_Stags.size());
		} else 
		    sleep(1); //this is posix sleep for 1 second
	    }
    }
    //////////////////////////////////////////////////////////////////////////////////
    void referral() {
	string _Stag(MAX_TAG_LENGTH,' '); mSkt >> timeout(10*Time::Second) >> _Stag;
	Tag::validate(_Stag);
	if (const Object* pObject = Object::available(_Stag)) {
	    IA _Referral = Server::next_holder(pObject);
	    if (sVerbosity>1) log_info(string("Referral request for ")+_Stag+string(" from ")+mSkt.remote_ia().str()+string(" ; suggesting ")+_Referral.str());
	    mSkt << timeout(10*Time::Second) << _Referral;
	} else if (sVerbosity>1)
	    log_info(string("Referral request for ")+_Stag+string(" from ")+mSkt.remote_ia().str()+string(" ; Unavailable."));
    }
    //////////////////////////////////////////////////////////////////////////////////
    void request() {
	string _Stag(MAX_TAG_LENGTH,' '); mSkt >> timeout(10*Time::Second) >> _Stag;
	Tag::validate(_Stag);
	if (const Object* pObject = Object::available(_Stag)) {
	    if (sVerbosity>1) log_info(string("Request for ")+_Stag+string(" from ")+mSkt.remote_ia().str()+string(" ; Sending."));
	    pObject->send(mSkt);
	} else if (is_user() and Tag::address(_Stag) != sLocal) {
	    if (sVerbosity>1) log_info(string("Request by user triggered fetch of ")+_Stag);
	    Object::fetch(_Stag,sProxy.empty() ? IA(Tag::address(_Stag)) : IA(sProxy));
	} else if (sVerbosity>1)
	    log_info(string("Request for ")+_Stag+string(" from ")+mSkt.remote_ia().str()+string(" ; Unavailable."));
    }
    //////////////////////////////////////////////////////////////////////////////////
    void alias() {
	if (!is_user()) throw rte(string("Denied alias access to unknown user")+mSkt.remote_ia().str());
	string _Stag(MAX_TAG_LENGTH,' '),_Alias(100,' ');
	mSkt >> timeout(10*Time::Second) >> _Stag >> _Alias;
	Tag::validate(_Stag);
	if (Tag::address(_Stag) != sLocal) throw rte("Denied alias request for non-local tag");
	if (!Object::available(_Stag)) throw rte("Denied alias request for unknown local tag");
	if (_Alias.find_first_not_of(URI_CHARSET)!=string::npos)
	    throw rte("Illegal alias");
	mSkt << timeout(10*Time::Second) << string("ww://")+Tag::address(_Stag)+"//"+_Alias;;
	smAliasMutex.lock();
	smAliases[_Alias] = _Stag;
	smAliasMutex.unlock();
	if (sVerbosity>0) log_info(string("New alias ")+_Alias+" -> "+_Stag);
    }
    //////////////////////////////////////////////////////////////////////////////////
    void resolve() {
	string _Alias(100,' '); mSkt >> timeout(10*Time::Second) >> _Alias;
	smAliasMutex.lock();
	map<string,string>::iterator i = smAliases.find(_Alias);
	string _Stag = (i != smAliases.end() ? i->second : "");
	smAliasMutex.unlock();
	mSkt << timeout(10*Time::Second) << _Stag;
    }
    //////////////////////////////////////////////////////////////////////////////////
    void directory(Task* pTask) {
	vector<string> _Stags;
	Object::directory(_Stags);
	for (vector<string>::iterator i = _Stags.begin(); pTask->is_running() && i != _Stags.end(); i++)
	    mSkt << timeout(10*Time::Second) << *i;
    }
    //////////////////////////////////////////////////////////////////////////////////
    void mirror() {
	if (!is_user()) throw rte(string("Denied mirror access to unknown user")+mSkt.remote_ia().str());
	string _Address(256,' ');
	ui32 _UpdateInterval;
	mSkt >> timeout(10*Time::Second) >> _Address >> _UpdateInterval;
	IA ia(_Address);
	if (!ia or ia.port()==0) throw rte(string("Not mirroring illegal address ")+ia.str());
	Mirror::mirror(_Address,_UpdateInterval);
	mSkt << timeout(10*Time::Second) << ui8(0);
    }
    //////////////////////////////////////////////////////////////////////////////////
    void name() {
	if (!is_user()) throw rte(string("Denied name access to unknown user")+mSkt.remote_ia().str());
	mSkt << timeout(10*Time::Second) << sLocal;
    }
    public:
    static vector<IS> smUsers;
    static void initialise() {
	ifstream is((sCache+string("aliases")).c_str());
	try {
	    is.exceptions(ios_base::failbit|ios_base::badbit);
	    while (true) {
		string _Alias,_Stag; is >> _Alias >> _Stag;
		smAliases[_Alias] = _Stag;
		if (sVerbosity>1) log_info(string("Loaded alias ")+_Alias+" -> "+_Stag);
	    }
	} catch (const exception& ex) { if (is.bad()) throw rte("Error loading aliases"); }
	smpManager = new JobManager(0,sMaxClients);
    }
    static void release() {
	delete smpManager;
	try {
	    ofstream os((sCache+string("aliases")).c_str());
	    os.exceptions(ios_base::failbit|ios_base::badbit);
	    for (map<string,string>::iterator i = smAliases.begin(); i != smAliases.end(); i++)
		os << i->first << " " << i->second << endl;
	} catch(const exception& ex) { throw rte("Error writing aliases"); }
    }
    static void wait_for_vacancy() { smpManager->wait_for_vacancy(); }
    static void create(Socket clientSkt) { smpManager->submit(new Handler(clientSkt)); }
};

JobManager* Handler::smpManager;
Mutex Handler::smAliasMutex;
map<string,string> Handler::smAliases;
vector<IS> Handler::smUsers;

//////////////////////////////////////////////////////////////////////////////////
class CacheLoader : public Task {
    static Thread* smpThread;
    static DIR* mpTopDir;
    //////////////////////////////////////////////////////////////////////////////////
    Task::EExitCode execute() {
	try {
	    for (struct dirent* top = readdir(mpTopDir); is_running() && top != NULL; top = readdir(mpTopDir)) {
		string _Address(top->d_name);
		if (_Address[0]=='.' or _Address=="aliases" or _Address=="mirror") continue;
		if (DIR* sd = opendir((sCache+_Address).c_str())) {
		    for (struct dirent* sub = readdir(sd); is_running() && sub != NULL; sub = readdir(sd)) try {
			string fn(sub->d_name);
			if (fn[0]=='.') continue;
			string _Hash = fn.substr(0,Digest::STRING_LENGTH);
			string::size_type hyphen = fn.find('-');
			string _Label = (hyphen==string::npos ? "" : fn.substr(hyphen+1));
			string _Stag = Tag::create(_Address,Digest(_Hash),_Label);
			Object::fetch(_Stag,IA(sLocal));
		    } catch (const exception& ex){ log_error(string("Unexpected exception while loading cache: ")+ex.what()); }
		    closedir(sd);
		} else log_error(string("Couldn't open cache subdirectory: ")+(sCache+_Address).c_str());
	    }
	    closedir(mpTopDir);
	    if (sVerbosity>0) log_info("Cache Loading complete.");
	} catch(const exception& ex) {
	    log_error(string("CacheLoader caught unexpected exception: ")+ex.what());
	    throw ex;
	}
	return Task::DeleteMe;
    }
    public:
    static void initialise() { 
	if ((mpTopDir = opendir(sCache.c_str())))
	    (smpThread = new Thread())->allocate_task(new CacheLoader);
	else
	    throw rte(string("Couldn't open cache directory: ")+sCache.c_str());
    }
    static void release() { smpThread->stop_task(); delete smpThread; }
};
Thread* CacheLoader::smpThread=NULL;
DIR* CacheLoader::mpTopDir;

//////////////////////////////////////////////////////////////////////////////////
class Loader : public Task {
    static Thread* smpThread;
    static map<string,string> smAliases;
    //////////////////////////////////////////////////////////////////////////////////
    Task::EExitCode execute() {
	try {
	    {
		Socket _Skt(Socket::TCP);
		_Skt.set_reusable().connect(IA(sTarget)).set_nonblocking();
		_Skt << timeout(10*Time::Second) << MODE_USER << IA(sLocal).str() << ui32(smStags.size());
		while (is_running() and smStags.size())
		    for (set<string>::const_iterator i = smStags.begin(); is_running() && i!=smStags.end(); i++)
			if (sTarget==sLocal or Object::available(*i)) {
			    _Skt << timeout(10*Time::Second) << *i;
			    smStags.erase(i);
			    break; //set::erase doesn't return next iterator
			}
			else sleep(100);
			for (ui32 _Remaining=1; is_running() && _Remaining>0;) try {
			    _Skt >> timeout(Time::Second) >> _Remaining;
			    if (smbProgress) log_info(String(_Remaining)+string(" remaining"));	 
			} catch(const DescriptorExTimeout& ex) {}
	    }
	    for (set<string>::iterator i = smDownloads.begin(); is_running() && i!= smDownloads.end(); i++) {
		dynamic_cast<const File*>(Object::available(*i))->extract(smAliases[*i]);
		if (sVerbosity>0) log_success(Tag::label(*i));
	    }
	} catch(const exception& ex) { smError = ex.what(); }
	return Task::DeleteMe;
    }
    public:
    static set<string> smDownloads;
    static set<string> smStags;
    static bool smbProgress;
    static string smError;
    static void initialise() { (smpThread = new Thread())->allocate_task(new Loader); }
    static bool is_idle() { return (smpThread->is_idle()); }
    static void release() {
	smpThread->stop_task();
	delete smpThread;
	if (smError.size()) throw rte(string("Loader exited due to error: ")+smError);
    }
    //////////////////////////////////////////////////////////////////////////////////
    static void download(string _Stag) {
	string _ResolvedStag = Tag::validate(_Stag);
	string _Filename = Tag::label(_ResolvedStag);
	struct stat st;
	if (stat(_Filename.c_str(),&st) == 0) {
	    MemoryMap mm(_Filename,0,st.st_size);
	    Digest _Digest(mm.ptr(),st.st_size);
	    if (_Digest.str() == Tag::hash(_ResolvedStag)) {
		if (sVerbosity>0) log_info(string("Not downloading ")+_ResolvedStag+string(" (already exists)"));
		return;
	    }
	}
	smDownloads.insert(_ResolvedStag);
	smStags.insert(_ResolvedStag);
	if (_ResolvedStag != _Stag) smAliases[_ResolvedStag] = _Stag.substr(_Stag.rfind('/')+1);
    }
};
Thread* Loader::smpThread=NULL;
map<string,string> Loader::smAliases;
set<string> Loader::smDownloads; //list of files to extract
set<string> Loader::smStags; //Combined list of files and blocks
bool Loader::smbProgress = false;
string Loader::smError;

//////////////////////////////////////////////////////////////////////////////////
class Ww : public Daemon {
    bool mbDownloads,mbUploads,mbAliases,mbMirrors;
    set<string> mUploads;
    map<string,string> mAliases; // alias,tag
    map<string,ui32> mMirrors;
    string mStartupDir;
    //////////////////////////////////////////////////////////////////////////////////
    void Ww::help() {
	cout << "\t--ad/address        address<:port>\n"
	    << "\t--bs/block-size     kilobytes (default 30)\n"
	    << "\t--ca/cache          path\n"
	    << "\t--vc/verify-cache   path\n"
	    << "\t--us/user           ip|address</subnet bits> ...\n"
	    << "\t--ms/max-streams    number (default 10)\n"
	    << "\t--mc/max-clients    number (default 100)\n"
	    << "\t--do/download       URI ...\n"
	    << "\t--up/upload         filename ...\n"
	    << "\t--al/alias          URI/alias ...\n"
	    << "\t--mi/mirror         address<:port> update_interval (hours, 0=cancel)\n"
	    << "\t--ve/verbosity      0<=number<=2 (default 1)\n" 
	    << "\t--pr/progress\n" 
	    << endl;
    }
    //////////////////////////////////////////////////////////////////////////////////
    int Ww::process_param(map<string,vstring>& _Params) {
	IA::cache_size(1000);
	try {
	    if (char* pCwd = getcwd(NULL,0)) {
		mStartupDir = string(pCwd);
		free(pCwd);
		if (*(mStartupDir.rbegin()) != '/') mStartupDir.push_back('/');
	    } else throw rte("getcwd() failed");

	    map<string,vstring>::iterator i;

	    while ((i=_Params.find(string("ve"))) != _Params.end()
		    || (i=_Params.find(string("verbosity"))) != _Params.end()) {
		if (i->second.size() != 1) throw rte("Illegal --verbosity parameter");
		sVerbosity = atoi(i->second.front().c_str());
		if (sVerbosity<0 or sVerbosity>2) throw rte("Illegal --verbosity parameter");
		_Params.erase(i);
	    }
	    while ((i=_Params.find(string("pr"))) != _Params.end()
		    || (i=_Params.find(string("progress"))) != _Params.end()) {
		if (!i->second.empty()) throw rte("Illegal --progress parameter");
		Loader::smbProgress = true;
		_Params.erase(i);
	    }
	    while ((i=_Params.find(string("ad"))) != _Params.end()
		    || (i=_Params.find(string("address"))) != _Params.end()) {
		if (i->second.size() != 1) throw rte("Illegal --address parameter");
		string _Address = i->second.front();
		if (_Address.find(':') == string::npos) _Address += (string(":")+String(DEFAULT_PORT));
		sTarget = _Address;
		if (!IA(sTarget) or IA(sTarget).port()==0) throw rte("Invalid --address parameter");
		_Params.erase(i);
	    }
	    while ((i = _Params.find(string("bs"))) != _Params.end()
		    || (i = _Params.find(string("block-size"))) != _Params.end()) {
		if (i->second.size() != 1) throw rte("Illegal --block-size parameter");
		sBlockSize = atoi(i->second.front().c_str()) * KILOBYTES;
		_Params.erase(i);
	    }
	    while ((i=_Params.find(string("ca"))) != _Params.end()
		    || (i=_Params.find(string("cache"))) != _Params.end()) {
		if (i->second.size() != 1) throw rte("Too many --cache parameters");
		sCache = i->second.front();
		if (sCache[0] != '/') sCache = mStartupDir+sCache;
		if (chdir(sCache.c_str()) != 0) throw rte("Illegal cache directory");
		_Params.erase(i);
	    }
	    while ((i=_Params.find(string("vc"))) != _Params.end()
		    || (i=_Params.find(string("verify-cache"))) != _Params.end()) {
		if (!i->second.empty()) throw rte("Illegal --verify-cache parameter");
		Block::smbVerifyCache = true;
		_Params.erase(i);
	    }
	    while ((i=_Params.find(string("us"))) != _Params.end()
		    || (i=_Params.find(string("user"))) != _Params.end()) {
		for (vstring::const_iterator j = i->second.begin(); j != i->second.end(); j++) {
		    IS _User(*j);
		    if (!_User) throw rte(string("Illegal user address ")+*j);
		    Handler::smUsers.push_back(_User);
		}
		_Params.erase(i);
	    }
	    while ((i=_Params.find(string("ms"))) != _Params.end()
		    || (i=_Params.find(string("max-streams"))) != _Params.end()) {
		if (i->second.size() != 1) throw rte("Too many --max-streams parameters");
		sMaxStreams = atoi(i->second.front().c_str());
		if (sMaxStreams < 1 || sMaxStreams > 10000) throw rte("Illegal --max-streams parameter (1 - 10000)");
		_Params.erase(i);
	    }
	    while ((i=_Params.find(string("mc"))) != _Params.end()
		    || (i=_Params.find(string("max-clients"))) != _Params.end()) {
		if (i->second.size() != 1) throw rte("Too many --max-clients parameters");
		sMaxClients = atoi(i->second.front().c_str());
		if (sMaxClients < 1 || sMaxClients > 10000) throw rte("Illegal --max-clients parameter (1 - 10000)");
		_Params.erase(i);
	    }
	    while ((i = _Params.find(string("do"))) != _Params.end()
		    || (i = _Params.find(string("download"))) != _Params.end()) {
		for (vstring::iterator j = i->second.begin(); j != i->second.end(); j++)
		    Loader::download(j->substr(0,5) == "ww://" ?  j->substr(5) : *j);
		_Params.erase(i);
		mbDownloads=true;
		if (mbUploads or mbAliases or mbMirrors) throw rte("Can only do one of upload,download,alias,mirror");
	    }
	    while ((i = _Params.find(string("up"))) != _Params.end()
		    || (i = _Params.find(string("upload"))) != _Params.end()) {
		for (vstring::iterator j = i->second.begin(); j != i->second.end(); j++) {
		    string _Fn = *j;
		    if (_Fn[0] != '/') _Fn = mStartupDir+_Fn;
		    mUploads.insert(_Fn);
		}
		_Params.erase(i);
		mbUploads=true;
		if (mbDownloads or mbAliases or mbMirrors) throw rte("Can only do one of upload,download,alias,mirror");
	    }
	    while ((i = _Params.find(string("al"))) != _Params.end()
		    || (i = _Params.find(string("alias"))) != _Params.end()) {
		for (vstring::iterator j = i->second.begin(); j != i->second.end(); j++) {
		    string _Tmp = (j->substr(0,5) == "ww://" ?  j->substr(5) : *j);
		    string::size_type _Slash = _Tmp.rfind('/');
		    if (_Slash == string::npos or _Slash+1==_Tmp.size()) throw("Illegal --alias parameter");
		    string _Alias = _Tmp.substr(_Slash+1);
		    if (_Alias.find_first_not_of(URI_CHARSET)!=string::npos)
			throw rte(string("Illegal characters in alias : ")+_Alias);
		    mAliases[_Alias] = Tag::validate(_Tmp.substr(0,_Slash));
		}
		_Params.erase(i);
		mbAliases=true;
		if (mbUploads or mbDownloads) throw rte("Can only do one of upload,download,alias");
	    }
	    while ((i=_Params.find(string("mi"))) != _Params.end()
		    || (i=_Params.find(string("mirror"))) != _Params.end()) {
		if (i->second.size() != 2) throw rte("Illegal --mirror parameter");
		string _Address = i->second.front();
		if (_Address.find(':') == string::npos) _Address += (string(":")+String(DEFAULT_PORT));
		ui32 _UpdateInterval = atoi(i->second.back().c_str());
		mMirrors[_Address] = _UpdateInterval * Time::Hour;
		_Params.erase(i);
		mbMirrors=true;
		if (mbUploads or mbDownloads) throw rte("Can only do one of upload,download,alias,mirror");
	    }
	    //Read any tags from stdin
	    streamsize _Avail = cin.rdbuf()->in_avail();
	    char* pBuf = new char[_Avail + 1];
	    cin.read(pBuf,_Avail);
	    pBuf[_Avail]=0;
	    istringstream in(pBuf);
	    delete [] pBuf;
	    string _Stag;
	    while (in >> _Stag) {
		Loader::download(_Stag.substr(0,5) != "ww://" ? _Stag : _Stag.substr(5));
		mbDownloads=true;
		if (mbUploads or mbAliases or mbMirrors) throw rte("Can only do one of upload,download,alias,mirror");
	    }
	}
	catch(const rte& ex) { cout << ex.what() << endl; return 1; }
	catch(const exception& ex) {
	    cout << "Unexpected exception while parsing parameters: " << ex.what() << endl; return 1;
	}

	return 0;
    }
    //////////////////////////////////////////////////////////////////////////////////
    void recursive_delete(string _Path) {
	if (DIR* dir = opendir(_Path.c_str())) {
	    for (struct dirent* pDentry = readdir(dir); pDentry != NULL; pDentry = readdir(dir)) {
		string name(pDentry->d_name);
		if (name != "." and name != "..") recursive_delete(_Path+string("/")+name);
	    }
	    if (rmdir(_Path.c_str()) !=0) throw rte(string("Couldn't rmdir ")+_Path);
	} else if (unlink(_Path.c_str()) !=0) throw rte(string("Couldn't unlink ")+_Path);
    }
    //////////////////////////////////////////////////////////////////////////////////
    void write_block(string _Filename,ui32 _Offset,ui32 _Size,deque<Digest>& _Digests,Digestor& _Digestor) {
	MemoryMap mm(_Filename,_Offset,_Size);
	_Digestor.feed(mm.ptr(),_Size);									
	_Digests.push_back(Digest(mm.ptr(),_Size));
	string _Stag = Tag::create(sTarget,_Digests.back(),"");
	try {
	    ofstream os((sCache+_Stag).c_str());
	    os.exceptions(ios_base::failbit|ios_base::badbit);
	    os.write((char*) mm.ptr(),_Size);
	} catch(const exception& ex) { throw rte("Error writing to cache"); }
	Loader::smStags.insert(_Stag);
    }
    //////////////////////////////////////////////////////////////////////////////////
    void create_cache() {
	for (set<string>::iterator i = mUploads.begin(); is_running() && i != mUploads.end(); i++) {
	    if (sVerbosity>1) log_info(string("Caching file: ")+*i);
	    struct stat st;
	    if (stat(i->c_str(),&st) != 0) throw rte(string("Nonexistent file: ") + *i);
	    Digestor _Digestor;
	    mkdir((sCache+sTarget).c_str(),S_IRWXU|S_IRWXG|S_IROTH|S_IXOTH);
	    deque<Digest> _Digests;
	    for (ui32 b=0; b<st.st_size/sBlockSize; b++)
		write_block(*i,b*sBlockSize,sBlockSize,_Digests,_Digestor);
	    if (st.st_size%sBlockSize > 0)
		write_block(*i,(st.st_size/sBlockSize)*sBlockSize,st.st_size%sBlockSize,_Digests,_Digestor);
	    string _Label = (i->find_last_of("/") == string::npos ?
		    *i : i->substr(i->find_last_of("/")+1));
	    string _Stag = Tag::create(sTarget,_Digestor.extract(),_Label);
	    try {
		ofstream os((sCache+_Stag).c_str());
		os.exceptions(ios_base::failbit|ios_base::badbit);
		for (deque<Digest>::const_iterator j = _Digests.begin(); j != _Digests.end(); j++)
		    os << *j << endl;
	    } catch(const exception& ex) { throw rte("Error writing to cache"); }
	    Loader::smStags.insert(_Stag);
	    log_success(string("ww://")+_Stag);
	}
    }
    public:
    Ww() : Daemon("Ww",MAJOR_VERSION,MINOR_VERSION) {
	mbDownloads = mbUploads = mbAliases = mbMirrors = false;
	Socket::initialise();
    }
    ~Ww() { Socket::release(); }
    //////////////////////////////////////////////////////////////////////////////////
    Task::EExitCode Ww::execute() {
	try {
	    if (const char* address = getenv("WW_PROXY"))
		if (!IA(sProxy = address))
		    throw rte("WW_PROXY doesn't resolve to valid address");

	    if (mbAliases) {
		for (map<string,string>::iterator i = mAliases.begin(); i != mAliases.end(); i++) {
		    Socket s(Socket::TCP);
		    s.set_reusable().connect(IA(Tag::address(i->second))).set_nonblocking();
		    string _FullAlias(MAX_TAG_LENGTH,' ');
		    s << timeout(10*Time::Second) << MODE_ALIAS << i->second << i->first >> _FullAlias;
		    log_success(_FullAlias);
		}
	    } else if (mbMirrors) {
		if (sTarget.empty()) sTarget = sProxy;
		if (sTarget.empty()) throw rte("No target specified for mirror command");
		for (map<string,ui32>::iterator i = mMirrors.begin(); i != mMirrors.end(); i++) {
		    Socket s(Socket::TCP); s.set_reusable().connect(IA(sTarget)).set_nonblocking();
		    ui8 res; s << timeout(10*Time::Second) << MODE_MIRROR << i->first << i->second >> res;
		    if (sVerbosity>0) log_info(string("Server ")+sTarget+string(" agreed to mirror ")+i->first);
		}
	    } else if (!mbDownloads or Loader::smDownloads.size()) {
		if ((sbTemporaryCache=sCache.empty())) {
		    char _Dir[] = "/tmp/ww-cache-XXXXXX";
		    if (NULL == mkdtemp(_Dir)) throw rte("Couldn't create a temporary cache directory");
		    sCache = _Dir;
		    if (sVerbosity>1) log_warning(string("Using temporary cache directory: ")+sCache);
		}
		if (*(sCache.rbegin()) != '/') sCache.push_back('/');

		Socket _Tcp(Socket::TCP);

		if (mbUploads) {
		    if (sTarget.empty()) sTarget = sProxy;
		    if (sTarget.empty()) throw rte("No target specified for uploads");
		    Socket _Skt(Socket::TCP);
		    sLocal = _Skt.set_reusable().connect(IA(sTarget)).local_ia().ip_string();
		    try {
			string _RealTarget(256,' ');
			_Skt << set_nonblocking() << timeout(10*Time::Second) << MODE_NAME >> _RealTarget;
			if (IA(sTarget) != IA(_RealTarget))
			    throw rte("Targets real name resolves to different IP address");
			if ( sTarget != _RealTarget) {
			    if (sVerbosity>0)
				log_warning(string("Target ")+sTarget+string(" should be referred to as ")+_RealTarget);
			    sTarget = _RealTarget;
			}
		    }
		    catch(const SocketEx& sex) { if (sVerbosity>0) log_warning("Couldn't verify target name (old version?)"); }
		    catch(const rte& ex) { throw rte(string("Error verifying target name: ")+ex.what()); }
		    //Set the ephemeral port
		    sLocal = _Tcp.set_reusable().bind(IA(sLocal)).local_ia().str();
		} else if (mbDownloads) {
		    if (!sTarget.empty()) sProxy = sTarget;					 
		    if (sProxy.empty()) {
			char _Buf[512];
			if (gethostname(_Buf,sizeof(_Buf)) != 0) throw rte("Couldn't get local host name");
			string _Name(_Buf);
			if (!IA(_Name)) throw rte(string("Couldn't resolve local host name ")+_Name);
			sLocal = IA(_Name).ip_string();
		    } else
			sLocal = Socket(Socket::TCP).connect(IA(sProxy)).local_ia().ip_string();
		    //This sets the ephemeral port
		    sTarget = sLocal = _Tcp.set_reusable().bind(IA(sLocal)).local_ia().str();
		} else { //Server mode
		    if (sTarget.empty()) throw rte("You must specify a valid local address");		 	
		    sLocal = sTarget; //This needs to be the user supplied string, not the ip equivalent
		    sProxy="";
		    _Tcp.set_reusable().bind(IA(sTarget)).local_ia().str();
		}

		if (sVerbosity>1) log_info(string("Local address: ")+sLocal);
		if (sVerbosity>1 and sProxy.size()) log_info(string("Proxy address: ")+sProxy);

		if (mbUploads or mbDownloads) Handler::smUsers.push_back(IS(sLocal));

		sClock.start();
		Server::initialise();
		Notifier::initialise();
		Object::initialise();
		Mirror::initialise();
		Handler::initialise();
		create_cache();
		if (mbUploads or !mbDownloads) CacheLoader::initialise();
		if (mbUploads or mbDownloads) Loader::initialise();
		else log_info("Initialisation complete. Running...");

		_Tcp.listen(sMaxClients);
		while (is_running() && ((!mbUploads && !mbDownloads) || !Loader::is_idle())) try {
		    Handler::wait_for_vacancy();
		    si32 _Timeout = Time::Second;
		    DescriptorGroup sg;
		    sg.add(DescriptorGroup::Readable,_Tcp);
		    sg.select(_Timeout); //throws DescriptorExTimeout on timeout
		    if (Socket s = sg.get(DescriptorGroup::Readable)) try {
			Handler::create(s.accept());
		    } catch(const DescriptorEx& ex) { 
			if (sVerbosity>0) log_info(string("Ww::execute(); accept failed: ")+ex.what());
		    }
		}
		catch(const DescriptorExTimeout& ex) {}
		catch(const rte& ex) { log_warning(ex.what()); }

		if (mbUploads or mbDownloads) Loader::release();
		if (mbUploads or !mbDownloads) CacheLoader::release();
		Handler::release();
		Mirror::release();
		Object::release();
		Notifier::release();
		Server::release();
	    }
	}
	catch(const exception& ex) {
	    log_error(string("ww.execute() caught an unexpected exception: ")+ex.what());
	    mExitCode = 1;
	}

	if (sbTemporaryCache and !sCache.empty()) {
	    if (sVerbosity>1) log_info("Deleting temporary cache directory");
	    recursive_delete(sCache);
	}
	return Task::KeepMe;	//Do *not* delete this task object on exit.
    }
} ww;
