// Synthetic test double for process/argv plumbing ONLY. No speech recognition.
#include <fstream>
#include <string>
#include <vector>
int main(int argc,char** argv){
    if(argc!=13)return 2;
    const std::vector<std::string> expected={"--model","","--file","","--language","auto","--output-srt","--output-file","","--no-prints","--threads","4"};
    for(int i=1;i<argc;++i)if(!expected[std::size_t(i-1)].empty()&&expected[std::size_t(i-1)]!=argv[i])return 3;
    std::ifstream model(argv[2],std::ios::binary),audio(argv[4],std::ios::binary);
    char riff[4]{};audio.read(riff,4);
    if(!model||!audio||std::string(riff,4)!="RIFF")return 4;
    std::ofstream out(std::string(argv[9])+".srt",std::ios::binary);
    out<<"1\n00:00:00,000 --> 00:00:01,000\nSynthetic fixture first\n\n2\n00:00:01,000 --> 00:00:02,000\nSynthetic fixture second\n\n";
    return out?0:5;
}
