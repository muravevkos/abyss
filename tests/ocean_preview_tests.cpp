#include "abyss/OceanPreview.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
static void check(bool b,const char* s){if(!b){std::cerr<<"FAIL "<<s<<'\n';std::exit(1);}}
int main(){
 auto ocean=abyss::FftOcean::create({});
 check(ocean.has_value(),"FFT ocean");
 auto frame=ocean->evaluate(1.0);
 auto a=abyss::OceanPreview::render(frame,320,180);
 auto b=abyss::OceanPreview::render(frame,320,180);
 check(a.width==320&&a.height==180&&a.rgb.size()==320*180*3,"dimensions");
 check(a.rgb==b.rgb,"deterministic image");
 check(*std::max_element(a.rgb.begin(),a.rgb.end())>*std::min_element(a.rgb.begin(),a.rgb.end()),"non-flat image");
 check(abyss::OceanPreview::render(frame,0,180).rgb.empty(),"invalid dimensions");
 check(abyss::OceanPreview::render(frame,5000,180).rgb.empty(),"large dimensions");
 auto different=ocean->evaluate(4.0);
 auto c=abyss::OceanPreview::render(different,320,180);
 check(a.rgb!=c.rgb,"waves evolve visually");
 auto n=abyss::FftOcean::normalAt(frame,0,0);
 check(n.y>0&&std::abs(n.x*n.x+n.y*n.y+n.z*n.z-1)<1e-10,"normal");
 std::cout<<"CPU preview deterministic and time-varying\n";
}