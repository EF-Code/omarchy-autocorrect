#include "engine.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <string>
#include <vector>
int main(int argc,char **argv){
    if(argc<2||argc>4){std::cerr<<"usage: autocorrect-cli DATA_DIRECTORY [--dictionary|--uncached|--legacy|--weighted|--build-cache OUTPUT]\n";return 2;}
    const std::string mode=argc>=3?argv[2]:"";
    if(argc==4&&mode!="--build-cache")return 2;
    if(argc==3&&mode!="--dictionary"&&mode!="--uncached"&&mode!="--legacy"&&mode!="--weighted")return 2;
    autocorrect::Engine engine(argv[1]);
    if(!engine.ready()){std::cerr<<"Model or vocabulary data unavailable\n";return 1;}
    if(argc==4)return engine.build_score_cache(argv[3])?0:1;
    const auto selected=mode=="--dictionary"?autocorrect::Mode::Dictionary:mode=="--uncached"?autocorrect::Mode::UncachedModel:mode=="--legacy"?autocorrect::Mode::LegacyModel:mode=="--weighted"?autocorrect::Mode::WeightedModel:autocorrect::Mode::Model;
    std::string line;
    while(std::getline(std::cin,line)){
        const auto start=std::chrono::steady_clock::now();
        auto r=engine.correct(line,selected);
        const auto elapsed=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
        std::cout<<r.text<<'\t'<<r.confidence<<'\t'<<r.candidates<<'\t'<<elapsed<<'\n';
    }
}
