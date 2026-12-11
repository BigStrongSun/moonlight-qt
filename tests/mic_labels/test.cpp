#include "microphonelabels.h"
#include <QCoreApplication>
#include <QDebug>
#include <thread>
#include <vector>
#include <atomic>
int main(int argc, char** argv) {
 QCoreApplication app(argc, argv);
 MicrophoneLabels labels([] { return 42u; });
 QByteArray a("private-device-one"), b("private-device-two");
 const auto x=labels.label(a), y=labels.label(b);
 if (x==y || x.contains(QString::fromLatin1(a)) || y.contains(QString::fromLatin1(b))) return 1;
 for(int i=0;i<1000;i++) if(labels.label(a)!=x || labels.label(b)!=y) return 2;
 MicrophoneLabels wrap([] { return 0xffffffffu; });
 if(wrap.label(a)==wrap.label(b)) return 3;
 std::atomic<bool> ok{true}; std::vector<std::thread> threads;
 for(int t=0;t<8;t++) threads.emplace_back([&] { for(int i=0;i<5000;i++) if(labels.label(a)!=x || labels.label(b)!=y) ok=false; });
 for(auto& t:threads) t.join(); if(!ok.load()) return 4;
 qInfo()<<"PASS stable collision-safe concurrent process labels"; return 0;
}
