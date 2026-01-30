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
#ifndef DAEMON_H
#define DAEMON_H

#include "libcore/core.hpp"
#include "libcore/thread.hpp"

//////////////////////////////////////////////////////////////////////////////////
namespace core {

    //////////////////////////////////////////////////////////////////////////////////
    class Daemon : public Task
    {
	private:
	    std::string mName;
	    int mMajorVersion;
	    int mMinorVersion;
	    static bool smbDaemon;
	private:
	    static void signal_handler(int _Signum);
	private:
	    void daemonize();
	    void run_in_foreground();
	protected:
	    Daemon(const char* sServiceName,int _MajorVersion,int _MinorVersion);
	    virtual ~Daemon();
	    virtual int process_param(std::map<std::string,vstring>& _Params) { return 0; } //Returns exitcode
	    virtual void help() {}
	    static bool is_daemon() { return smbDaemon; }
	public:
	    int mExitCode;
	    static Daemon* smpThis;
	    int entry_point(std::map<std::string,vstring>& _Params); //Returns exit code for main() to return
	    //Log functions
	    friend void log_success(const std::string& msg);
	    friend void log_error(const std::string& msg);
	    friend void log_warning(const std::string& msg);
	    friend void log_info(const std::string& msg);
	    //Override CTask::Execute() to do the work. Should return when QueryStatus() returns Stopping
    };

} //namespace core
//////////////////////////////////////////////////////////////////////////////////

#endif // DAEMON_H
