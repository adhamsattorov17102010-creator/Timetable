// Standalone test of the same loopback and planner handlers, without a Windows desktop.
#define LOCAL_INTEGRATION_TEST
#include "PhoneLink.h"
#include <fstream>
#include <iostream>
#include <thread>
#include <csignal>
#include <cassert>
int main(int argc,char**argv){
    if(auto v=std::getenv("TIMETABLE_TEST_CODE");v&&string(v).size()==64)std::copy_n(v,64,pairedKey);
    std::signal(SIGPIPE,SIG_IGN);
    std::ifstream in(argc>1?argv[1]:"../Timetable.html",std::ios::binary);
    string html(std::istreambuf_iterator<char>(in),{});
    assert(!html.empty());
    Json p=parseJSON(starter);
    if(argc>2){std::ifstream saved(argv[2]);if(saved.good())saved>>p;}
    desktop::Server app;desktop::Session session;
    if(!app.start())return 1;
    View view=View::Auto;
    mobile::Link phones;const string path=argc>2?argv[2]:"link-test";
    Json settings=Json::object();
    {std::ifstream f(path+".config");if(f.good())f>>settings;}
    phones.initialize(settings,[&](const Json& value){std::ofstream f(path+".config");f<<value.dump();return !!f;});
    std::cout<<app.url()<<std::endl;
    for(int i=0;i<12000;i++){
        if(argc>3&&i%10==0){std::ifstream mode(argv[3]);string command;if(mode>>command)view=readView(command);}
        app.pump([&](desktop::Client& c,const string& raw){
            session.request(c,raw,html,p,view,[&](const Json& snapshot,School&& school,View v){
                if(argc>2){std::ofstream snapshotFile(argv[2]);snapshotFile<<snapshot.dump();}
                std::cerr<<viewName(v)<<" / "<<school.examCount<<" exams / "<<school.tables[0][0][1].item.name<<"\n";
                p=snapshot;return true;
            });
        });
        {
            std::ifstream command(path+".command");
            string text;if(command>>text){command.close();std::remove((path+".command").c_str());phones.action(text);}
            phones.tick(p,[&](const Json& data,School&&){p=data;std::ofstream f(path);f<<p.dump();session.revision++;return !!f;});
            static string before;string now=phones.status().dump();
            if(before!=now){std::ofstream f(path+".status");f<<now;before=now;}
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
    app.closeAll();
}
