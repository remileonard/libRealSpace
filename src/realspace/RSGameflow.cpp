#include "RSGameflow.h"
#include "RSGameflow.h"
#include "../commons/IFFSaxLexer.h"
#include "../strike_commander/SCenums.h"

#include <unordered_map>
#include <string>
#include <functional>

RSGameFlow::RSGameFlow() {
}

RSGameFlow::~RSGameFlow() {
}

void RSGameFlow::InitFromRam(uint8_t* data, size_t size) {
	IFFSaxLexer lexer;

	std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
	handlers["GAME"] = std::bind(&RSGameFlow::parseGAME, this, std::placeholders::_1, std::placeholders::_2);
	handlers["WRLD"] = std::bind(&RSGameFlow::parseWRLD, this, std::placeholders::_1, std::placeholders::_2);
	handlers["LOAD"] = std::bind(&RSGameFlow::parseLOAD, this, std::placeholders::_1, std::placeholders::_2);
	handlers["MLST"] = std::bind(&RSGameFlow::parseMLST, this, std::placeholders::_1, std::placeholders::_2);
	handlers["WNGS"] = std::bind(&RSGameFlow::parseWNGS, this, std::placeholders::_1, std::placeholders::_2);
	handlers["STAT"] = std::bind(&RSGameFlow::parseSTAT, this, std::placeholders::_1, std::placeholders::_2);

	lexer.InitFromRAM(data, size, handlers);
}

void RSGameFlow::parseGAME(uint8_t* data, size_t size) {
	IFFSaxLexer lexer;

	std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
	handlers["MISS"] = std::bind(&RSGameFlow::parseMISS, this, std::placeholders::_1, std::placeholders::_2);

	lexer.InitFromRAM(data, size, handlers);
}

void RSGameFlow::parseMISS(uint8_t* data, size_t size) {
	IFFSaxLexer lexer;
	this->tmpmiss = new MISS();
	std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
	handlers["INFO"] = std::bind(&RSGameFlow::parseMISS_INFO, this, std::placeholders::_1, std::placeholders::_2);
	handlers["EFCT"] = std::bind(&RSGameFlow::parseMISS_EFCT, this, std::placeholders::_1, std::placeholders::_2);
	handlers["SCEN"] = std::bind(&RSGameFlow::parseMISS_SCEN, this, std::placeholders::_1, std::placeholders::_2);

	lexer.InitFromRAM(data, size, handlers);

	this->game.game[this->tmpmiss->info.ID] = this->tmpmiss;
}

void RSGameFlow::parseMISS_INFO(uint8_t* data, size_t size) {
	ByteStream bs(data, size);
	this->tmpmiss->info.ID = bs.ReadByte();
	if (!bs.IsEndOfStream()) {
		this->tmpmiss->info.UNKOWN = bs.ReadByte();
	}
}

void RSGameFlow::parseMISS_EFCT(uint8_t* data, size_t size) {
	if (size < 1) {
		return;
	}
	ByteStream stream(data, size);
	this->tmpmiss->efct = new std::vector<EFCT *>();
	this->parseOpCode(data, size, this->tmpmiss->efct);
}

void RSGameFlow::parseMISS_SCEN(uint8_t* data, size_t size) {
	IFFSaxLexer lexer;
	this->tmpgfsc = new GAMEFLOW_SCEN();

	std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
	handlers["INFO"] = std::bind(&RSGameFlow::parseMISS_SCEN_INFO, this, std::placeholders::_1, std::placeholders::_2);
	handlers["SPRT"] = std::bind(&RSGameFlow::parseMISS_SCEN_SPRT, this, std::placeholders::_1, std::placeholders::_2);
	
	lexer.InitFromRAM(data, size, handlers);
	this->tmpmiss->scen.push_back(this->tmpgfsc);
}

void RSGameFlow::parseMISS_SCEN_INFO(uint8_t* data, size_t size) {
	ByteStream bs(data, size);
	this->tmpgfsc->info.ID = bs.ReadByte();
	if (!bs.IsEndOfStream()) {
		this->tmpgfsc->info.UNKOWN = bs.ReadByte();
	}
}

void RSGameFlow::parseMISS_SCEN_SPRT(uint8_t* data, size_t size) {
	IFFSaxLexer lexer;
	this->tmpscsp = new GAMEFLOW_SPRT();
	this->tmpscsp->efct = nullptr;
	this->tmpscsp->requ = nullptr;
	
	std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
	handlers["INFO"] = std::bind(&RSGameFlow::parseMISS_SCEN_SPRT_INFO, this, std::placeholders::_1, std::placeholders::_2);
	handlers["EFCT"] = std::bind(&RSGameFlow::parseMISS_SCEN_SPRT_EFCT, this, std::placeholders::_1, std::placeholders::_2);
	handlers["REQU"] = std::bind(&RSGameFlow::parseMISS_SCEN_SPRT_REQU, this, std::placeholders::_1, std::placeholders::_2);

	lexer.InitFromRAM(data, size, handlers);
	this->tmpgfsc->sprt.push_back(this->tmpscsp);
}

void RSGameFlow::parseMISS_SCEN_SPRT_INFO(uint8_t* data, size_t size) {
	ByteStream bs(data, size);
	this->tmpscsp->info.ID = bs.ReadByte();
	if (!bs.IsEndOfStream()) {
		this->tmpscsp->info.UNKOWN = bs.ReadByte();
	}
}
void RSGameFlow::parseOpCode(uint8_t *data, size_t size, std::vector<EFCT *>* efct_list) {
	ByteStream stream(data, size);
	while (!stream.IsEndOfStream()) {
		EFCT* efct = new EFCT();
		efct->opcode = stream.ReadByte();
		efct->value = stream.ReadByte();
		efct_list->push_back(efct);
	}
}
void RSGameFlow::parseMISS_SCEN_SPRT_EFCT(uint8_t* data, size_t size) {
	if (size < 1) {
		return;
	}
	this->tmpscsp->efct = new std::vector<EFCT *>();
	this->parseOpCode(data, size, this->tmpscsp->efct);
}
void RSGameFlow::parseRequBytes(uint8_t* data, size_t size, std::vector<REQU *>* requ_list) {
	ByteStream stream(data, size);
	while (!stream.IsEndOfStream()) {
		uint8_t op = stream.ReadByte();
		if (stream.IsEndOfStream()) {
			break;
		}
		REQU* requ = new REQU();
		requ->op = op;
		requ->value = stream.ReadByte();
		requ_list->push_back(requ);
	}
}
void RSGameFlow::parseMISS_SCEN_SPRT_REQU(uint8_t* data, size_t size) {
	if (size < 2) {
		return;
	}
	this->tmpscsp->requ = new std::vector<REQU *>();
	this->parseRequBytes(data, size, this->tmpscsp->requ);
}

void RSGameFlow::parseWRLD(uint8_t* data, size_t size) {
	IFFSaxLexer lexer;

	std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
	handlers["MAPS"] = std::bind(&RSGameFlow::parseWRLD_MAPS, this, std::placeholders::_1, std::placeholders::_2);
	
	lexer.InitFromRAM(data, size, handlers);
}

void RSGameFlow::parseWRLD_MAPS(uint8_t* data, size_t size) {
	IFFSaxLexer lexer;
	this->tmpmap = new MAP();
	this->tmpmap->sped = new SPED();
	this->tmpmap->sped->speed = 1.0f;
	std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
	handlers["INFO"] = std::bind(&RSGameFlow::parseWRLD_MAPS_INFO, this, std::placeholders::_1, std::placeholders::_2);
	handlers["SPED"] = std::bind(&RSGameFlow::parseWRLD_MAPS_SPED, this, std::placeholders::_1, std::placeholders::_2);
	handlers["DATA"] = std::bind(&RSGameFlow::parseWRLD_MAPS_DATA, this, std::placeholders::_1, std::placeholders::_2);

	lexer.InitFromRAM(data, size, handlers);
	this->game.wrld[this->tmpmap->info.ID] = this->tmpmap;
}

void RSGameFlow::parseWRLD_MAPS_INFO(uint8_t* data, size_t size) {
	ByteStream bs(data, size);
	this->tmpmap->info.ID = bs.ReadByte();
	if (!bs.IsEndOfStream()) {
		this->tmpmap->info.UNKOWN = bs.ReadByte();
	}
}

void RSGameFlow::parseWRLD_MAPS_SPED(uint8_t* data, size_t size) {
	ByteStream bs(data, size);
	int32_t value = bs.ReadInt32LE();
	this->tmpmap->sped->speed = (float)value / 4096.0f;
	printf("GAMEFLOW: MAPS %d, SPED %d, %.3f pixel par image\n", this->tmpmap->info.ID, value, this->tmpmap->sped->speed);
}

void RSGameFlow::parseWRLD_MAPS_DATA(uint8_t* data, size_t size) {
	MAP_DATA* tmpmapdata = new MAP_DATA();
	ByteStream bs(data, size);
	int nbpoint = bs.ReadByte();
	for (int read = 0; read < nbpoint; read++) {
		MAP_POINT* tmp_point = new MAP_POINT();
		tmp_point->x = bs.ReadShort();
		tmp_point->y = bs.ReadShort();
		tmp_point->label = bs.ReadStringNoSize(size);
		tmpmapdata->points.push_back(tmp_point);
	}
	this->tmpmap->data = tmpmapdata;
}

void RSGameFlow::parseLOAD(uint8_t* data, size_t size) {
	IFFSaxLexer lexer;

	std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
	handlers["LOAD"] = std::bind(&RSGameFlow::parseLOAD_LOAD, this, std::placeholders::_1, std::placeholders::_2);

	lexer.InitFromRAM(data, size, handlers);
}

void RSGameFlow::parseLOAD_LOAD(uint8_t* data, size_t size) {
	if (size < 1)
		return;
	LOAD* tmpload = new LOAD();
	ByteStream bs(data, size);
	while (!bs.IsEndOfStream()) {
		tmpload->load.push_back(bs.ReadByte());
	}
	this->game.load.push_back(tmpload);
}

void RSGameFlow::parseMLST(uint8_t* data, size_t size) {
	IFFSaxLexer lexer;
	this->tmpmisslt = new MLST();
	std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
	handlers["DATA"] = std::bind(&RSGameFlow::parseMLST_DATA, this, std::placeholders::_1, std::placeholders::_2);
	handlers["PRTL"] = std::bind(&RSGameFlow::parseMLST_PRTL, this, std::placeholders::_1, std::placeholders::_2);

	lexer.InitFromRAM(data, size, handlers);
	this->game.mlst = tmpmisslt;
}

void RSGameFlow::parseMLST_DATA(uint8_t* data, size_t size) {
	if (size < 8)
		return;
	ByteStream stream(data, size);
	while (!stream.IsEndOfStream()) {
		std::string* misname = new std::string(stream.ReadString(8));
		this->tmpmisslt->data.push_back(misname);
	}
}

void RSGameFlow::parseMLST_PRTL(uint8_t* data, size_t size) {
	if (size < 9)
		return;
	ByteStream stream(data, size);
	while (!stream.IsEndOfStream()) {
		std::string* prtlst = new std::string(stream.ReadString(9));
		this->tmpmisslt->prtl.push_back(prtlst);
	}
}

void RSGameFlow::parseWNGS(uint8_t* data, size_t size) {
	IFFSaxLexer lexer;

	std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
	handlers["WING"] = std::bind(&RSGameFlow::parseWNGS_WING, this, std::placeholders::_1, std::placeholders::_2);
	
	lexer.InitFromRAM(data, size, handlers);
}

void RSGameFlow::parseWNGS_WING(uint8_t* data, size_t size) {
	IFFSaxLexer lexer;
	this->tmpwings = new WING();
	std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
	handlers["INFO"] = std::bind(&RSGameFlow::parseWNGS_WING_INFO, this, std::placeholders::_1, std::placeholders::_2);
	handlers["PILT"] = std::bind(&RSGameFlow::parseWNGS_WING_PILT, this, std::placeholders::_1, std::placeholders::_2);
	handlers["ORDR"] = std::bind(&RSGameFlow::parseWNGS_WING_ORDR, this, std::placeholders::_1, std::placeholders::_2);

	lexer.InitFromRAM(data, size, handlers);
	this->game.wngs.push_back(tmpwings);
}

void RSGameFlow::parseWNGS_WING_INFO(uint8_t* data, size_t size) {
	ByteStream bs(data, size);
	this->tmpwings->info.ID = bs.ReadByte();
	this->tmpwings->type = (WingType)bs.ReadByte();
	this->tmpwings->info.UNKOWN = (uint8_t)this->tmpwings->type;
	printf("GAMEFLOW: WING %d, type %d\n", this->tmpwings->info.ID, (int)this->tmpwings->type);
}

void RSGameFlow::parseWNGS_WING_PILT(uint8_t* data, size_t size) {
	ByteStream bs(data, size);
	while (!bs.IsEndOfStream()) {
		this->tmpwings->pilt.push_back(bs.ReadByte());
	}
}

void RSGameFlow::parseWNGS_WING_ORDR(uint8_t* data, size_t size) {
	ByteStream bs(data, size);
	while (!bs.IsEndOfStream()) {
		this->tmpwings->ordr.push_back(bs.ReadByte());
	}
	printf("GAMEFLOW: WING %d, ORDR de %zu pilotes\n", this->tmpwings->info.ID, this->tmpwings->ordr.size());
}

void RSGameFlow::parseSTAT(uint8_t* data, size_t size) {
	IFFSaxLexer lexer;

	std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
	handlers["CHNG"] = std::bind(&RSGameFlow::parseSTAT_CHNG, this, std::placeholders::_1, std::placeholders::_2);
	
	lexer.InitFromRAM(data, size, handlers);
}

void RSGameFlow::parseSTAT_CHNG(uint8_t* data, size_t size) {
	if (size < 1)
		return;
	IFFSaxLexer lexer;
	this->tmpstat = new CHNG();
	this->tmpstat->cash = nullptr;
	this->tmpstat->pilt = nullptr;
	this->tmpstat->weap = nullptr;
	this->tmpstat->over = nullptr;
	std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
	handlers["INFO"] = std::bind(&RSGameFlow::parseSTAT_CHNG_INFO, this, std::placeholders::_1, std::placeholders::_2);
	handlers["PILT"] = std::bind(&RSGameFlow::parseSTAT_CHNG_PILT, this, std::placeholders::_1, std::placeholders::_2);
	handlers["CASH"] = std::bind(&RSGameFlow::parseSTAT_CHNG_CASH, this, std::placeholders::_1, std::placeholders::_2);
	handlers["OVER"] = std::bind(&RSGameFlow::parseSTAT_CHNG_OVER, this, std::placeholders::_1, std::placeholders::_2);
	handlers["WEAP"] = std::bind(&RSGameFlow::parseSTAT_CHNG_WEAP, this, std::placeholders::_1, std::placeholders::_2);
	
	lexer.InitFromRAM(data, size, handlers);
	this->game.stat[this->tmpstat->info.ID] = tmpstat;
}

void RSGameFlow::parseSTAT_CHNG_INFO(uint8_t* data, size_t size) {
	ByteStream bs(data, size);
	this->tmpstat->info.ID = bs.ReadByte();
	if (!bs.IsEndOfStream()) {
		this->tmpstat->info.UNKOWN = bs.ReadByte();
	}
}

void RSGameFlow::parseSTAT_CHNG_PILT(uint8_t* data, size_t size) {
	std::vector<PILT_CHANGE *>* tpilt = new std::vector<PILT_CHANGE*>();
	ByteStream bs;
	bs.Set(data, size);
	while (!bs.IsEndOfStream()) {
		PILT_CHANGE *pil = new PILT_CHANGE();
		pil->op = bs.ReadByte();
		pil->pilot_id = bs.ReadByte();
		pil->air = bs.ReadByte();
		pil->value = bs.ReadUShort();
		tpilt->push_back(pil);
	}
	this->tmpstat->pilt = tpilt;
}

void RSGameFlow::parseSTAT_CHNG_CASH(uint8_t* data, size_t size) {
	CHNG_CASH *cash_op;
	ByteStream bs;
	bs.Set(data, size);
	cash_op = new CHNG_CASH();
	cash_op->op = bs.ReadByte();
	cash_op->value = bs.ReadInt32LE();
	
	this->tmpstat->cash = cash_op;
}

void RSGameFlow::parseSTAT_CHNG_OVER(uint8_t* data, size_t size) {
	CHNG_CASH *cash_op;
	ByteStream bs;
	bs.Set(data, size);
	cash_op = new CHNG_CASH();
	cash_op->op = bs.ReadByte();
	cash_op->value = bs.ReadInt32LE();
	this->tmpstat->over = cash_op;
}

void RSGameFlow::parseSTAT_CHNG_WEAP(uint8_t* data, size_t size) {
	std::vector<WEAP_CHANGE*>* tweap = new std::vector<WEAP_CHANGE*>();
	ByteStream bs;
	bs.Set(data, size);
	while (!bs.IsEndOfStream()) {
		WEAP_CHANGE *weap = new WEAP_CHANGE();
		weap->op = bs.ReadByte();
		weap->weap_id = bs.ReadByte();
		weap->value = bs.ReadUShort();
		tweap->push_back(weap);
	}
	this->tmpstat->weap = tweap;
}