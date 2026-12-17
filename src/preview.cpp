#include "abyss/FftOcean.hpp"
#include "abyss/OceanPreview.hpp"
#include <fstream>
#include <iostream>
int main(int argc,char** argv){
 auto ocean=abyss::FftOcean::create({});
 if(!ocean){std::cerr<<"Failed to create FFT ocean\n";return 1;}
 auto frame=ocean->evaluate(3.0);
 auto image=abyss::OceanPreview::render(frame,1280,720);
 if(image.rgb.empty())return 2;
 const char* path=argc>1?argv[1]:"abyss-preview.ppm";
 std::ofstream out(path,std::ios::binary);
 if(!out){std::cerr<<"Cannot open output\n";return 3;}
 out<<"P6\n"<<image.width<<" "<<image.height<<"\n255\n";
 out.write(reinterpret_cast<const char*>(image.rgb.data()),std::streamsize(image.rgb.size()));
 if(!out){std::cerr<<"Write failed\n";return 4;}
 std::cout<<"Wrote "<<path<<" ("<<image.width<<"x"<<image.height<<")\n";
}