#include "pageforge.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <list>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

namespace pf { namespace {
class Lru final : public Policy {
    std::list<int> order; std::unordered_map<int,std::list<int>::iterator> pos;
public:
    void RecordAccess(int p) override { auto i=pos.find(p); if(i!=pos.end()) order.erase(i->second); order.push_back(p); pos[p]=std::prev(order.end()); }
    int Evict() override { if(order.empty()) throw std::logic_error("evict empty LRU"); return order.front(); }
    void Remove(int p) override { auto i=pos.find(p); if(i!=pos.end()){order.erase(i->second);pos.erase(i);} }
    std::size_t Size() const override{return pos.size();}
};
class Clock final : public Policy {
    std::vector<std::optional<int>> slots; std::vector<bool> ref; std::size_t hand=0; std::optional<std::size_t> replacement;
    std::unordered_map<int,std::size_t> pos;
public:
    explicit Clock(std::size_t n):slots(n),ref(n,false){}
    void RecordAccess(int p) override {
        auto i=pos.find(p); if(i!=pos.end()){ref[i->second]=true;return;}
        std::size_t at;
        if(replacement){at=*replacement;replacement.reset();}
        else {at=0;while(at<slots.size()&&slots[at])++at;if(at==slots.size()) throw std::logic_error("clock load without eviction");}
        slots[at]=p;ref[at]=true;pos[p]=at;
    }
    int Evict() override { if(slots.empty())throw std::logic_error("zero-frame clock"); for(;;){if(!slots[hand]){hand=(hand+1)%slots.size();continue;} if(ref[hand]){ref[hand]=false;hand=(hand+1)%slots.size();}else {replacement=hand;int v=*slots[hand];hand=(hand+1)%slots.size();return v;}} }
    void Remove(int p) override {auto i=pos.find(p);if(i!=pos.end()){slots[i->second].reset();ref[i->second]=false;pos.erase(i);}}
    std::size_t Size()const override{return pos.size();}
};
class Lru2 final : public Policy {
    struct H {std::size_t first, second, count;}; std::unordered_map<int,H> h;std::size_t t=0;
public:
    void RecordAccess(int p) override {auto i=h.find(p); if(i==h.end()) h[p]={t,t,1}; else {i->second.first=i->second.second;i->second.second=t;++i->second.count;}++t;}
    int Evict() override {if(h.empty())throw std::logic_error("evict empty LRU-2"); auto best=h.begin();for(auto i=h.begin();i!=h.end();++i){auto a=i->second,b=best->second;bool earlier=a.count<2 && (b.count>=2 || a.first<b.first);bool olderBoth=a.count>=2&&b.count>=2&&a.first<b.first; if(earlier||olderBoth)best=i;}return best->first;}
    void Remove(int p)override{h.erase(p);}std::size_t Size()const override{return h.size();}
};
class Arc final : public Policy {
    std::list<int> t1,t2,b1,b2;std::unordered_map<int,int> where;double p=0;std::size_t c;bool incoming_b2=false,drop_t1=false;
    void erase_from(std::list<int>& l,int x){l.remove(x);}
public:
    explicit Arc(std::size_t n):c(n){}
    void OnMiss(int x) override {
        auto q=where.find(x);
        incoming_b2=false;drop_t1=false;bool ghost_hit=false;
        if(q!=where.end()&&q->second==3){ghost_hit=true;p=std::min<double>(static_cast<double>(c),p+std::max<double>(static_cast<double>(b2.size())/std::max<std::size_t>(1,b1.size()),1));}
        else if(q!=where.end()&&q->second==4){ghost_hit=true;p=std::max<double>(0,p-std::max<double>(static_cast<double>(b1.size())/std::max<std::size_t>(1,b2.size()),1));incoming_b2=true;}
        if(c==0)throw std::logic_error("zero-frame ARC");
        if(!ghost_hit){if(t1.size()+b1.size()==c){if(t1.size()<c){if(!b1.empty()){int d=b1.front();b1.pop_front();where.erase(d);}}else if(b1.empty())drop_t1=true;}
        else if(t1.size()+t2.size()+b1.size()+b2.size()>=c&&t1.size()+t2.size()+b1.size()+b2.size()==2*c&&!b2.empty()){int d=b2.front();b2.pop_front();where.erase(d);}}
    }
    void RecordAccess(int x)override{auto i=where.find(x);if(i!=where.end()&&i->second==1){erase_from(t1,x);t2.push_back(x);where[x]=2;return;}if(i!=where.end()&&i->second==2){erase_from(t2,x);t2.push_back(x);return;}if(i!=where.end()&&i->second==3)erase_from(b1,x);else if(i!=where.end()&&i->second==4)erase_from(b2,x);if(incoming_b2){t2.push_back(x);where[x]=2;}else{t1.push_back(x);where[x]=1;}incoming_b2=false;}
    int Evict()override{if(t1.empty()&&t2.empty())throw std::logic_error("evict empty ARC");if(drop_t1&&!t1.empty())return t1.front();if(t1.empty())return t2.front();if(t2.empty())return t1.front();bool take1=static_cast<double>(t1.size())>p||(incoming_b2&&static_cast<double>(t1.size())==p);return take1?t1.front():t2.front();}
    void Remove(int x)override{auto i=where.find(x);auto a=std::find(t1.begin(),t1.end(),x),b=std::find(t2.begin(),t2.end(),x);if(a!=t1.end()){t1.erase(a);if(drop_t1){where.erase(x);drop_t1=false;}else{b1.push_back(x);where[x]=3;}}else if(b!=t2.end()){t2.erase(b);b2.push_back(x);where[x]=4;}else if(i!=where.end()){erase_from(b1,x);erase_from(b2,x);where.erase(x);}}
    std::size_t Size()const override{return t1.size()+t2.size();}
};
struct Op {char type;int a,b;};
std::vector<Op> read_ops(const std::string& path){std::ifstream in(path);if(!in)throw std::runtime_error("cannot open operations file: "+path);std::vector<Op> v;std::string line;while(std::getline(in,line)){auto h=line.find_first_not_of(" \t\r");if(h==std::string::npos||line[h]=='#')continue;std::istringstream s(line);char c;int a,b=0;if(!(s>>c>>a))throw std::runtime_error("bad operation: "+line);if(c=='S'&&!(s>>b))throw std::runtime_error("bad range: "+line);v.push_back({c,a,b});}return v;}
}

std::unique_ptr<Policy> make_policy(const std::string& n,std::size_t f){if(n=="lru")return std::make_unique<Lru>();if(n=="clock")return std::make_unique<Clock>(f);if(n=="lru2")return std::make_unique<Lru2>();if(n=="arc")return std::make_unique<Arc>(f);throw std::invalid_argument("policy must be lru, clock, lru2, or arc");}
std::vector<Access> read_trace(const std::string& path){std::ifstream in(path);if(!in)throw std::runtime_error("cannot open trace file: "+path);std::vector<Access> a;std::string line;while(std::getline(in,line)){auto h=line.find_first_not_of(" \t\r");if(h==std::string::npos||line[h]=='#')continue;std::istringstream s(line);int p;char m;if(!(s>>p>>m)||(m!='R'&&m!='W'))throw std::runtime_error("bad trace line: "+line);a.push_back({p,m});}return a;}
Stats run_pool(const std::vector<Access>& a,std::size_t f,Policy& policy){if(!f)throw std::invalid_argument("frames must be positive");std::unordered_set<int> resident,dirty;Stats st;std::size_t line=0;for(auto x:a){if(resident.count(x.page)){++st.hits;if(x.mode=='W')dirty.insert(x.page);policy.RecordAccess(x.page);}else{++st.misses;policy.OnMiss(x.page);if(resident.size()==f){int v=policy.Evict();if(!resident.count(v)){std::ostringstream msg;msg<<"policy selected nonresident page "<<v<<" for incoming page "<<x.page<<" at access "<<line;throw std::logic_error(msg.str());}++st.evictions;if(dirty.erase(v))++st.writebacks;resident.erase(v);policy.Remove(v);}resident.insert(x.page);if(x.mode=='W')dirty.insert(x.page);policy.RecordAccess(x.page);}++line;}return st;}
std::string pool_line(const std::string& p,std::size_t f,const Stats&s){double ratio=s.hits+ s.misses?static_cast<double>(s.hits)/(s.hits+s.misses):0;std::ostringstream o;o<<p<<','<<f<<','<<s.hits<<','<<s.misses<<','<<s.evictions<<','<<s.writebacks<<',';o.setf(std::ios::fixed);o.precision(4);o<<ratio;return o.str();}

IndexResult run_hash(const std::string& path){struct Bucket{int depth;std::set<int> keys;};std::map<int,Bucket> bs{{1,{1,{}}},{2,{1,{}}}};std::vector<int> dir{1,2};int gd=1,next=3,splits=0,doubles=0,found=0;std::vector<Access> a;auto touch=[&](int p,char m){a.push_back({p,m});};auto bucket=[&](int k){return dir[static_cast<unsigned>(k)&((1u<<gd)-1)];};for(auto op:read_ops(path)){if(op.type=='S')throw std::runtime_error("range scan is not supported by hash");if(op.type=='I'){for(;;){touch(0,'R');int id=bucket(op.a);auto& b=bs.at(id);if(b.keys.count(op.a)||b.keys.size()<4){touch(id,'W');b.keys.insert(op.a);break;}int oldDepth=b.depth;if(oldDepth==gd){std::size_t n=dir.size();dir.resize(n*2);for(std::size_t i=0;i<n;++i)dir[i+n]=dir[i];++gd;++doubles;}int newId=next++;++splits;Bucket nb{oldDepth+1,{}};b.depth=oldDepth+1;for(auto it=b.keys.begin();it!=b.keys.end();){if((static_cast<unsigned>(*it)>>oldDepth)&1u){nb.keys.insert(*it);it=b.keys.erase(it);}else ++it;}bs.emplace(newId,std::move(nb));for(std::size_t i=0;i<dir.size();++i)if(dir[i]==id&&((i>>oldDepth)&1u))dir[i]=newId;touch(id,'W');touch(newId,'W');touch(0,'W');}}else{touch(0,'R');int id=bucket(op.a);auto& b=bs.at(id);if(op.type=='G'){touch(id,'R');if(b.keys.count(op.a))++found;}else if(op.type=='D'){if(b.keys.count(op.a)){touch(id,'W');b.keys.erase(op.a);}else touch(id,'R');}}}std::ostringstream s;s<<"hash,"<<gd<<','<<bs.size()<<','<<splits<<','<<doubles<<','<<found<<','<<a.size();return{s.str(),std::move(a)};}

IndexResult run_btree(const std::string& path){struct Node{int id;bool leaf;std::vector<int> keys;std::vector<Node*> child;Node* next=nullptr;};std::vector<std::unique_ptr<Node>> store;int next=1,leafSplits=0,intSplits=0,found=0,rangeCount=0;auto make=[&](bool leaf){auto n=std::make_unique<Node>();n->id=next++;n->leaf=leaf;Node* p=n.get();store.push_back(std::move(n));return p;};Node* root=make(true);std::vector<Access>a;auto touch=[&](Node*n,char m){a.push_back({n->id,m});};auto leaf_for=[&](int k,bool doTouch){Node*n=root;while(!n->leaf){if(doTouch)touch(n,'R');std::size_t i=0;while(i<n->keys.size()&&k>=n->keys[i])++i;n=n->child[i];}return n;};for(auto op:read_ops(path)){if(op.type=='G'){Node*n=leaf_for(op.a,true);touch(n,'R');if(std::binary_search(n->keys.begin(),n->keys.end(),op.a))++found;}else if(op.type=='D'){Node*n=leaf_for(op.a,true);auto i=std::lower_bound(n->keys.begin(),n->keys.end(),op.a);if(i!=n->keys.end()&&*i==op.a){touch(n,'W');n->keys.erase(i);}else touch(n,'R');}else if(op.type=='S'){Node*n=leaf_for(op.a,true);touch(n,'R');for(;;){bool all=true;for(int k:n->keys){if(k>=op.a&&k<=op.b)++rangeCount;if(k>op.b)all=false;}if(n->keys.empty()||n->keys.back()>op.b||!n->next)break;n=n->next;touch(n,'R');(void)all;}}
        else if(op.type=='I'){Node*n=root;std::vector<Node*> parents;while(!n->leaf){touch(n,'R');parents.push_back(n);std::size_t i=0;while(i<n->keys.size()&&op.a>=n->keys[i])++i;n=n->child[i];}touch(n,'W');auto at=std::lower_bound(n->keys.begin(),n->keys.end(),op.a);if(at!=n->keys.end()&&*at==op.a)continue;n->keys.insert(at,op.a);if(n->keys.size()<=4)continue;
            ++leafSplits;Node*r=make(true);r->keys.assign(n->keys.begin()+3,n->keys.end());n->keys.resize(3);r->next=n->next;n->next=r;touch(r,'W');int sep=r->keys.front();Node* left=n;
            while(!parents.empty()){Node* par=parents.back();parents.pop_back();touch(par,'W');auto ci=std::find(par->child.begin(),par->child.end(),left);std::size_t ix=static_cast<std::size_t>(ci-par->child.begin());par->keys.insert(par->keys.begin()+ix,sep);par->child.insert(par->child.begin()+ix+1,r);if(par->keys.size()<=4){left=nullptr;break;}++intSplits;Node* nr=make(false);int promoted=par->keys[2];nr->keys.assign(par->keys.begin()+3,par->keys.end());nr->child.assign(par->child.begin()+3,par->child.end());par->keys.resize(2);par->child.resize(3);touch(nr,'W');left=par;r=nr;sep=promoted;}
            if(left){Node* nr=make(false);nr->keys={sep};nr->child={left,r};root=nr;touch(nr,'W');}
        }}int height=0;for(Node*n=root;n;n=n->leaf?nullptr:n->child[0])++height;std::ostringstream s;s<<"btree,"<<height<<','<<store.size()<<','<<leafSplits<<','<<intSplits<<','<<found<<','<<rangeCount<<','<<a.size();return{s.str(),std::move(a)};}
}
