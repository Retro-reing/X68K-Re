// license:BSD-3-Clause
// copyright-holders:Olivier Galibert
/*********************************************************************

    formats/dim_dsk.cpp

    DIM disk images

*********************************************************************/

#include "dim_dsk.h"

#include "ioprocs.h"

#include <cstring>
#include <tuple>


dim_format::dim_format()
{
}

const char *dim_format::name() const noexcept
{
	return "dim";
}

const char *dim_format::description() const noexcept
{
	return "DIM disk image";
}

const char *dim_format::extensions() const noexcept
{
	return "dim";
}

int dim_format::identify(util::random_read &io, uint32_t form_factor, const std::vector<uint32_t> &variants) const
{
	uint8_t h[16];
	auto const [err, actual] = read_at(io, 0xab, h, 16);
	if(err || (16 != actual))
		return 0;

	if(strncmp((const char *)h, "DIFC HEADER", 11) == 0)
		return FIFID_SIGN;

	uint8_t hdr[256];
	auto const [hdr_err, hdr_actual] = read_at(io, 0, hdr, 256);
	uint64_t file_len = 0;
	if(!hdr_err && hdr_actual == 256 && !io.length(file_len) && file_len > 256)
	{
		static const uint64_t trk_bytes[18] = { 8192, 9216, 7680, 9216, 0, 0, 0, 0, 0, 9216, 0, 0, 0, 0, 0, 0, 0, 3328 };
		if(hdr[0] < 18 && trk_bytes[hdr[0]] != 0)
		{
			uint64_t ntrk = 0;
			for(int i = 1; i <= 170; ++i)
				if(hdr[i]) ntrk++;
			if(ntrk > 0 && file_len == 256 + ntrk * trk_bytes[hdr[0]])
				return FIFID_SIZE;
		}
	}

	return 0;
}

bool dim_format::load(util::random_read &io, uint32_t form_factor, const std::vector<uint32_t> &variants, floppy_image &image) const
{
	std::error_condition err;
	size_t actual;
	int offset = 0x100;
	uint8_t h;
	uint8_t track_total = 77;
	int cell_count = form_factor == floppy_image::FF_35 ? 200000 : 166666;

	uint8_t hdr[256];
	std::tie(err, actual) = read_at(io, 0, hdr, 256);
	if (err || (256 != actual))
		return false;

	h = hdr[0];
	uint64_t ntrk = 0;
	for (int i = 1; i <= 170; ++i)
		if (hdr[i]) ntrk++;
	for (int i = 155; i <= 160; ++i)
		if (hdr[i]) { track_total = 80; break; }

	auto dim_params = [](uint8_t t, int &out_spt, int &out_gap3, int &out_size) -> bool {
		switch(t) {
		case 0:  out_spt = 8;  out_gap3 = 0x74; out_size = 3; return true;
		case 1:  out_spt = 9;  out_gap3 = 0x39; out_size = 3; return true;
		case 3:  out_spt = 9;  out_gap3 = 0x39; out_size = 3; return true;
		case 2:  out_spt = 15; out_gap3 = 0x54; out_size = 2; return true;
		case 9:  out_spt = 18; out_gap3 = 0x54; out_size = 2; return true;
		case 17: out_spt = 26; out_gap3 = 0x33; out_size = 1; return true;
		default: return false;
		}
	};

	int spt = 8, gap3 = 0x74, size = 3;
	if (!dim_params(h, spt, gap3, size)) {
		h = 0;
		dim_params(h, spt, gap3, size);
	}
	int bps = 128 << size;

	uint64_t file_len = 0;
	if (!io.length(file_len) && file_len > 256 && ntrk > 0) {
		uint64_t dsize = file_len - 256;
		if (dsize != ntrk * static_cast<uint64_t>(spt * bps)) {
			static const uint8_t candidates[] = { 0, 1, 2, 3, 9 };
			for (uint8_t cand : candidates) {
				int cspt = 0, cgap3 = 0, csize = 0;
				if (dim_params(cand, cspt, cgap3, csize)) {
					int cbps = 128 << csize;
					if (dsize == ntrk * static_cast<uint64_t>(cspt * cbps)) {
						h = cand;
						spt = cspt;
						gap3 = cgap3;
						size = csize;
						bps = cbps;
						break;
					}
				}
			}
		}
	}

	for(int track=0; track < track_total; track++)
		for(int head=0; head < 2; head++) {
			desc_pc_sector sects[30];
			uint8_t sect_data[10000];
			int trk_idx = track * 2 + head;
			bool present = (trk_idx < 170) && (hdr[1 + trk_idx] != 0);
			int trk_bytes = spt * bps;
			if (present) {
				std::tie(err, actual) = read_at(io, offset, sect_data, trk_bytes);
				if (err || actual < static_cast<size_t>(trk_bytes)) {
					if (actual < static_cast<size_t>(trk_bytes))
						memset(sect_data + actual, 0xe5, trk_bytes - actual);
				}
				offset += trk_bytes;
			} else {
				memset(sect_data, 0xe5, trk_bytes);
			}

			int sdatapos = 0;
			for(int i=0; i<spt; i++) {
				sects[i].track       = track;
				sects[i].head        = head;
				if(h == 1)  // handle 2HS sector layout
				{
					if(i == 0 && track == 0)
						sects[i].sector      = i+1;
					else
						sects[i].sector      = i+10;
				}
				else
					sects[i].sector      = i+1;
				sects[i].size         = size;
				sects[i].actual_size  = bps;
				sects[i].deleted      = false;
				sects[i].bad_data_crc = false;
				sects[i].bad_addr_crc = false;
				sects[i].weak         = false;
				sects[i].data         = &sect_data[sdatapos];
				sdatapos += bps;
			}

			build_pc_track_mfm(track, head, image, cell_count, spt, sects, gap3);
		}

	return true;
}


const dim_format FLOPPY_DIM_FORMAT;
