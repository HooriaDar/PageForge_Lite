#include "pageforge.hpp"
#include <iostream>
#include <stdexcept>
int main(int argc,char**argv){try{if(argc!=4){std::cerr<<"usage: sim <trace_file> <frames> <policy>\n";return 2;}auto f=static_cast<std::size_t>(std::stoull(argv[2]));auto p=pf::make_policy(argv[3],f);auto s=pf::run_pool(pf::read_trace(argv[1]),f,*p);std::cout<<pf::pool_line(argv[3],f,s)<<'\n';return 0;}catch(const std::exception&e){std::cerr<<"sim: "<<e.what()<<'\n';return 2;}}
