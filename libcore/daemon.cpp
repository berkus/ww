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
#include <ios>
#include <map>
#undef _DEBUG
#include "libcore/daemon.hpp"

//////////////////////////////////////////////////////////////////////////////////
namespace core {
    using namespace std;

    //////////////////////////////////////////////////////////////////////////////////
    bool Daemon::smbDaemon;
    Daemon* Daemon::smpThis = 0;

    //////////////////////////////////////////////////////////////////////////////////
    Daemon::Daemon(const char* sServiceName,int _MajorVersion,int _MinorVersion)
    {
	//Open the system log before we use DebugRegister
	openlog(sServiceName,LOG_PID,LOG_USER);

	debug_register(string("Daemon.Daemon(")+string(sServiceName)+string(",")+
		String(_MajorVersion)+string(",")+String(_MinorVersion)+string(")"));

	//Record the this pointer for the static member functions
	smpThis = this;
	mExitCode = 0;
	mName = sServiceName;
	mMajorVersion = _MajorVersion;
	mMinorVersion = _MinorVersion;
    }

    //////////////////////////////////////////////////////////////////////////////////
    Daemon::~Daemon()
    {
	debug_register("Daemon.~Daemon()");
	smpThis = 0;
    }

    //////////////////////////////////////////////////////////////////////////////////
    int Daemon::entry_point(map<string,vstring>& _Params)
    {
	debug_register("Daemon.EntryPoint()");

	if (_Params.find(string("help")) != _Params.end()) {
	    cout << "Options:\n\t--version\n\t--daemon\n";
	    help();
	    cout << endl;
	    return 0;
	}
	if (_Params.find(string("version")) != _Params.end()) {
	    cout<<mName<<" Version "<<mMajorVersion<<"."<<mMinorVersion<<endl;
	    return 0;
	}
	mExitCode = process_param(_Params);
	if (mExitCode != 0) return mExitCode;

	if (_Params.empty())
	    run_in_foreground();
	else if (_Params.size() > 1 || !_Params.begin()->second.empty()) {
	    cout << "Illegal parameters" << endl;
	    mExitCode = 1;
	}
	else if (_Params.begin()->first == "daemon")
	    daemonize();
	else {
	    cout << "Illegal parameters" << endl;
	    mExitCode = 1;
	}

	return mExitCode;
    }

    //////////////////////////////////////////////////////////////////////////////////
    void Daemon::daemonize()
    {
	debug_register("Daemon.Daemonize()");
	smbDaemon = true;

	try
	{
	    //Create a child process in the background using fork and kill the
	    //parent (foreground) process.
	    switch (fork())
	    {
		case -1: throw("fork()"); //fork error
		case 0:  break;           //child continues
		default: exit(0);         //parent exits
	    }

	    //A well-behaved daemon will close all the open file descriptors it inherited
	    //from its parent after the fork. This is especially important if the files
	    //are terminal devices, as they must be closed to allow the terminal state to
	    //reset when the user who starts the daemon logs out.
	    //Use the getrlimit() call to determine the maximum number of open file
	    //descriptors and close them. 
	    struct rlimit _ResourceLimit;
	    if (0!=getrlimit(RLIMIT_NOFILE, &_ResourceLimit)) throw("getrlimit()");
	    if (0 == _ResourceLimit.rlim_max) throw("Max open file descriptors is 0!!");
	    for (unsigned i=0;i<_ResourceLimit.rlim_max;i++) close(i);


	    //The process must change its process group. Process groups are used in
	    //distributing signals--those processes with the same group as the terminal
	    //are in the foreground and are allowed to read from the terminal. Those in
	    //a different group are considered in the background (and will be blocked if
	    //they attempt to read).
	    //Closing the controlling terminal and changing the session group prevents
	    //the daemon process from receiving implicit (i.e., not sent by the user with
	    //the kill command) signals from the previous group leader (commonly a shell).
	    //Processes are organized within process groups and process groups within
	    //sessions. With the setsid() system call, a new session (and thus, a new
	    //process group) is then created with the process as the new session leader. 
	    if (-1==setsid()) throw("setsid()");

	    //Once the daemon is without a controlling terminal, it must not re-acquire
	    //one. Controlling terminals are automatically acquired when a process group
	    //leader opens a terminal device. The easiest way to prevent this is to fork
	    //again after calling setsid(). The daemon runs in this second child. Since
	    //the parent (the session and process group leader) will terminate, the
	    //second child will obtain a new process group of zero (since it becomes a
	    //child of init). Therefore, it cannot acquire a new controlling terminal,
	    //since it is not a process leader.
	    switch (fork())
	    {
		case -1: throw("fork()");
		case 0:  break; /* child process */
		default: exit(0); /* parent process */
	    }

	    //Daemons are typically started at boot-up and remain running throughout the
	    //uptime life of the system. If a daemon was started from a mounted file
	    //system, it would be impossible to unmount the file system until the daemon
	    //was killed. As a result, it is a sensible daemon programming practice to
	    //change the current directory to root.
	    chdir("/");

	    //Daemons inherit umask information from the process which created them. To
	    //prevent problems with file creation later within the daemon, we set it to
	    //zero using umask()
	    umask(0);

	    //Many standard library routines may assume the three standard I/O descriptors
	    //are open. To avoid problems, we open all three descriptors connected to the
	    //harmless I/O device /dev/null. 
	    int fileDesc = open("/dev/null", O_RDWR); //stdin
	    (void) dup(fileDesc);                     //stdout
	    (void) dup(fileDesc);                     //stderr

	    //OK We're nearly ready to go.
	    log_info(mName+string(" v")+String(mMajorVersion)+string(".")+String(mMinorVersion)+string(" started."));
	    //Catch kill (SIGTERM) signals. (Really ought to use sigaction...)
	    signal(SIGTERM,signal_handler);
	    //Reinitialise our mutex (See posix threads docs for fork issues)
	    Mutex::Mutex();
	    //Now run the job!
	    set_status(Running);
	    execute();
	    log_info(mName+string(" v")+String(mMajorVersion)+string(".")+String(mMinorVersion)+string(" stopped."));
	    set_status(Stopped);
	}
	catch (const char* str)
	{
	    perror(str);
	    exit(1);
	}
    }

    //////////////////////////////////////////////////////////////////////////////////
    void Daemon::run_in_foreground()
    {
	debug_register("Daemon.Run()");
	smbDaemon = false;

	//Catch Ctrl-C (SIGINT) and kill (SIGTERM) signals
	signal(SIGTERM,signal_handler);
	signal(SIGINT,signal_handler);

	set_status(Running);
	execute();
    }


    //////////////////////////////////////////////////////////////////////////////////
    void Daemon::signal_handler(int _Signum)
    {
	switch (_Signum)
	{
	    case SIGINT: log_info("Signal SIGINT received. Stopping..."); break;
	    case SIGTERM: log_info("Signal SIGTERM received. Stopping..."); break;
	    default: log_info("Unxepected Signal %d received. Stopping..."); break;
	}
	//Set status WITHOUT LOCKING (which is illegal inside signal handlers)
	smpThis->set_status(Stopping,false);
	smpThis->mExitCode=1;
    }

    //////////////////////////////////////////////////////////////////////////////////
    Mutex sTerminalMutex;

    //////////////////////////////////////////////////////////////////////////////////
    void log_success(const string& msg)
    {
	if (Daemon::is_daemon()) {
	    syslog(LOG_NOTICE,msg.c_str());
	} else {
	    sTerminalMutex.lock(); cout << msg << endl; sTerminalMutex.unlock();
	}
    }

    //////////////////////////////////////////////////////////////////////////////////
    void log_error(const string& msg)
    {
	if (Daemon::is_daemon()) {
	    syslog(LOG_ERR,msg.c_str());
	} else {
	    sTerminalMutex.lock(); cerr << msg << endl; sTerminalMutex.unlock();
	}
    }

    //////////////////////////////////////////////////////////////////////////////////
    void log_warning(const string& msg)
    {
	if (Daemon::is_daemon()) {
	    syslog(LOG_WARNING,msg.c_str());
	} else {
	    sTerminalMutex.lock(); cerr << msg << endl; sTerminalMutex.unlock();
	}
    }

    //////////////////////////////////////////////////////////////////////////////////
    void log_info(const string& msg)
    {
	if (Daemon::is_daemon()) {
	    syslog(LOG_INFO,msg.c_str());
	} else {
	    sTerminalMutex.lock(); cerr << msg << endl; sTerminalMutex.unlock();
	}
    }

} //namespace core
//////////////////////////////////////////////////////////////////////////////////

//////////////////////////////////////////////////////////////////////////////////
int main(int argc,char* argv[])
{
    std::ios::sync_with_stdio(false); //Improves io performance, but don't use stdio!
    int exitCode;
    std::map<std::string,std::vector<std::string> > _Params;
    if (core::parse_param(argc,argv,_Params))
	exitCode = core::Daemon::smpThis->entry_point(_Params);
    else {
	std::cerr << "Parameter parsing failed!" << std::endl;
	exitCode = 1;
    }
    return exitCode;
}
