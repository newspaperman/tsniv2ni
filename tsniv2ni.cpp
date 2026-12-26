/*
    TS NI V.11 to NI G.703 
    Copyright (C) 2015 Newspaperman

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include<iostream>
#include<fstream>
#include<cstring>
#include<cstdlib>
#include<vector>

// using namespace std; fixes problems under Ubuntu 22.04 and 24.04

std::istream* inbuf;
std::ostream* outbuf;
bool active=false;
const char fsync0[]="\xff\x07\x3a\xb6";
const char fsync1[]="\xff\xf8\xc5\x49";
std::vector<char> frpd;
int count;

void processEti(char* buf, int len, bool isStarting) {
	if(isStarting) {
		if (len <= 0) return;
		if(active && count < 6140) {
			outbuf->write(frpd.data(),6140-count);	
		}
		active=true;
		count=0;
	}
	if(active) {
		if(isStarting) {
			if((static_cast<unsigned char>(buf[0]) & 0x01) == 0) {
				outbuf->write(fsync0,4);		
			} else {
				outbuf->write(fsync1,4);		
			}
		}
		int remaining = 6140 - count;
		if (remaining > 0) {
			int to_write = (len > remaining) ? remaining : len;
			outbuf->write(buf, to_write);
			count += to_write;
		}
		if (len > remaining) {
			std::cerr << "ETI frame overflow, truncating excess bytes" << std::endl;
		}
	}
}



int main(int argc, char** argv) {
	if(argc!=2) {
		fprintf(stderr,"Usage: %s <pid>\n",argv[0]);
		return 1;
	}
	char* endptr = nullptr;
	long target_pid = strtol(argv[1], &endptr, 10);
	if (*argv[1] == '\0' || *endptr != '\0' || target_pid < 0 || target_pid > 8191) {
		fprintf(stderr, "Error: Invalid PID '%s' (must be 0-8191)\n", argv[1]);
		return 1;
	}
	inbuf = &std::cin;
	outbuf = &std::cout;
	const int size = 200;
	std::vector<char> packets(size * 188);
	frpd.assign(6140, 0x55);
	count=0;
	while(1) {
		inbuf->read(packets.data(),size * 188);
		std::streamsize bytes_read = inbuf->gcount();
		if (bytes_read <= 0) break;
		std::streamsize valid_bytes = (bytes_read / 188) * 188;
		//outbuf->write(packets,size*188);
		for(std::streamsize i=0; i<valid_bytes;i+=188) {
				if (static_cast<unsigned char>(packets[i]) != 0x47) {
					std::cerr << "Sync byte error at offset " << i << std::endl;
					continue;
				}
				if (static_cast<unsigned char>(packets[i+1]) & 0x80) {
					std::cerr << "Transport error indicator set" << std::endl;
					continue;
				}
				int start=0;
				/*if((((packets[i+3])&0xC0))!=0x00) {
					std::cerr << "encrypted" << std::endl;	
					continue;
				}*/
				int pid=(unsigned char)(packets[i+1]);
				pid&=0x01F;
				pid<<=8;
				pid|=(unsigned char)(packets[i+2]);
				
				if(pid != target_pid) {
					continue;

				}
				if((((packets[i+3])&0x30)>>4)==0x03) {
					start++;
					//printf("%i<>",static_cast<unsigned char>(packet[4]));
					start+=static_cast<unsigned char>(packets[i+4]); //adaption + payload, offset addieren
					if(start> 183) {
						std::cerr << "wrong AF" << std::endl;	
						continue;
					}
				}
				else if(((((packets[i + 3])&0x30)>>4)==0x02)) {
					std::cerr<< "cont " << i << std::endl;
					continue; // nur adaption field
				}
				if((((packets[i+1])&0x40)>>4)==0x04) { //START INDICATOR
					start += 1;
					if(start > 183) {
						std::cerr << "wrong AF/pointer" << std::endl;
						continue;
					}
					processEti(&packets[i+4+start],184-start, true);
				} else {
					processEti(&packets[i+4+start],184-start, false);
				}
		}
	}
	return 0;
}
