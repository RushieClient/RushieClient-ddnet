#include "translate.h"

#include <base/dbg.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/http.h>
#include <engine/shared/json.h>
#include <engine/shared/jsonwriter.h>
#include <engine/shared/protocol.h>

#include <game/client/gameclient.h>
#include <game/localization.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <memory>

static void UrlEncode(const char *pText, char *pOut, size_t Length)
{
	if(Length == 0)
		return;
	size_t OutPos = 0;
	for(const char *p = pText; *p && OutPos < Length - 1; ++p)
	{
		unsigned char c = *(const unsigned char *)p;
		if(isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
		{
			if(OutPos >= Length - 1)
				break;
			pOut[OutPos++] = c;
		}
		else
		{
			if(OutPos + 3 >= Length)
				break;
			snprintf(pOut + OutPos, 4, "%%%02X", c);
			OutPos += 3;
		}
	}
	pOut[OutPos] = '\0';
}

const char *ITranslateBackend::EncodeTarget(const char *pTarget) const
{
	if(!pTarget || pTarget[0] == '\0')
		return DefaultConfig::TcTranslateTarget;
	return pTarget;
}

bool ITranslateBackend::CompareTargets(const char *pA, const char *pB) const
{
	if(pA == pB) // if(!pA && !pB)
		return true;
	if(!pA || !pB)
		return false;
	if(str_comp_nocase(EncodeTarget(pA), EncodeTarget(pB)) == 0)
		return true;
	return false;
}

class ITranslateBackendHttp : public ITranslateBackend
{
protected:
	using ITranslateBackend::ITranslateBackend;
	std::shared_ptr<IHttpRequest> m_pHttpRequest = nullptr;
	virtual bool ParseResponse(CTranslateResponse &Out) = 0;
	virtual bool ParseHttpError() const { return false; }

	void CreateHttpRequest(IHttp &Http, std::unique_ptr<IHttpRequest> pRequest)
	{
		pRequest->LogProgress(HTTPLOG::FAILURE);
		pRequest->FailOnErrorStatus(false);
		pRequest->Timeout(CTimeout{10000, 15000, 500, 10});

		m_pHttpRequest = std::move(pRequest);
		Http.Run(m_pHttpRequest);
	}

	void CreateHttpRequestPost(IHttp &Http, const char *pUrl, const char *pBody)
	{
		auto pPost = HttpPost(pUrl, reinterpret_cast<const unsigned char *>(pBody), str_length(pBody));
		pPost->HeaderString("Content-Type", "application/x-www-form-urlencoded");
		CreateHttpRequest(Http, std::move(pPost));
	}

public:
	std::optional<bool> Update(CTranslateResponse &Out) override
	{
		dbg_assert(m_pHttpRequest != nullptr, "m_pHttpRequest is nullptr");
		if(m_pHttpRequest->State() == EHttpState::RUNNING || m_pHttpRequest->State() == EHttpState::QUEUED)
			return std::nullopt;
		if(m_pHttpRequest->State() == EHttpState::ABORTED)
		{
			str_copy(Out.m_Text, "Aborted");
			return false;
		}
		if(m_pHttpRequest->State() != EHttpState::DONE)
		{
			str_copy(Out.m_Text, "Curl error, see console");
			return false;
		}
		if(m_pHttpRequest->StatusCode() != 200 && !ParseHttpError())
		{
			str_format(Out.m_Text, sizeof(Out.m_Text), "Got http code %d", m_pHttpRequest->StatusCode());
			return false;
		}
		return ParseResponse(Out);
	}
	~ITranslateBackendHttp() override
	{
		if(m_pHttpRequest)
			m_pHttpRequest->Abort();
	}
};

class CTranslateBackendLibretranslate : public ITranslateBackendHttp
{
private:
	bool ParseResponseJson(const json_value *pObj, CTranslateResponse &Out)
	{
		if(!pObj)
		{
			str_copy(Out.m_Text, "Response is not JSON");
			return false;
		}

		if(pObj->type != json_object)
		{
			str_copy(Out.m_Text, "Response is not object");
			return false;
		}

		const json_value *pError = json_object_get(pObj, "error");
		if(pError != &json_value_none)
		{
			if(pError->type != json_string)
				str_copy(Out.m_Text, "Error is not string");
			else
				str_copy(Out.m_Text, pError->u.string.ptr);
			return false;
		}

		const json_value *pTranslatedText = json_object_get(pObj, "translatedText");
		if(pTranslatedText == &json_value_none)
		{
			str_copy(Out.m_Text, "No translatedText");
			return false;
		}
		if(pTranslatedText->type != json_string)
		{
			str_copy(Out.m_Text, "translatedText is not string");
			return false;
		}

		const json_value *pDetectedLanguage = json_object_get(pObj, "detectedLanguage");
		if(pDetectedLanguage == &json_value_none)
		{
			str_copy(Out.m_Text, "No pDetectedLanguage");
			return false;
		}
		if(pDetectedLanguage->type != json_object)
		{
			str_copy(Out.m_Text, "pDetectedLanguage is not object");
			return false;
		}

		const json_value *pConfidence = json_object_get(pDetectedLanguage, "confidence");
		if(pConfidence == &json_value_none || ((pConfidence->type == json_double && pConfidence->u.dbl == 0.0f) ||
							      (pConfidence->type == json_integer && pConfidence->u.integer == 0)))
		{
			str_copy(Out.m_Text, "Unknown language");
			return false;
		}

		const json_value *pLanguage = json_object_get(pDetectedLanguage, "language");
		if(pLanguage == &json_value_none)
		{
			str_copy(Out.m_Text, "No language");
			return false;
		}
		if(pLanguage->type != json_string)
		{
			str_copy(Out.m_Text, "language is not string");
			return false;
		}

		str_copy(Out.m_Text, pTranslatedText->u.string.ptr);
		str_copy(Out.m_Language, pLanguage->u.string.ptr);

		return true;
	}

protected:
	bool ParseResponse(CTranslateResponse &Out) override
	{
		json_value *pObj = m_pHttpRequest->ResultJson();
		bool Res = ParseResponseJson(pObj, Out);
		json_value_free(pObj);
		return Res;
	}
	bool ParseHttpError() const override { return true; }

public:
	CTranslateBackendLibretranslate(IHttp &Http, const char *pText, const char *pTargetLang, const char *pName, bool Fedilab = false) :
		ITranslateBackendHttp(pName)
	{
		CJsonStringWriter Json = CJsonStringWriter();
		Json.BeginObject();
		Json.WriteAttribute("q");
		Json.WriteStrValue(pText);
		Json.WriteAttribute("source");
		Json.WriteStrValue("auto");
		Json.WriteAttribute("target");
		Json.WriteStrValue(EncodeTarget(pTargetLang));
		Json.WriteAttribute("format");
		Json.WriteStrValue("text");
		if(g_Config.m_TcTranslateKey[0] != '\0' && (!Fedilab || g_Config.m_TcTranslateEndpoint[0] != '\0'))
		{
			Json.WriteAttribute("api_key");
			Json.WriteStrValue(g_Config.m_TcTranslateKey);
		}
		Json.EndObject();
		const char *pDefaultUrl = Fedilab ? "https://translate.fedilab.app/translate" : "localhost:5000/translate";
		const char *pEndpoint = g_Config.m_TcTranslateEndpoint[0] == '\0' ? pDefaultUrl : g_Config.m_TcTranslateEndpoint;
		CreateHttpRequest(Http, HttpPostJson(pEndpoint, Json.GetOutputString().c_str()));
	}
};

class CTranslateBackendGoogle : public ITranslateBackendHttp
{
private:
	bool ParseResponseJson(const json_value *pObj, CTranslateResponse &Out)
	{
		if(!pObj)
		{
			str_copy(Out.m_Text, "Response is not JSON");
			return false;
		}
		if(pObj->type != json_array || json_array_length(pObj) < 3)
		{
			str_copy(Out.m_Text, "Unexpected response format");
			return false;
		}

		const json_value *pSentences = json_array_get(pObj, 0);
		if(!pSentences || pSentences->type != json_array)
		{
			str_copy(Out.m_Text, "No translated sentences");
			return false;
		}

		char aText[sizeof(Out.m_Text)] = "";
		const int NumSentences = json_array_length(pSentences);
		for(int i = 0; i < NumSentences; i++)
		{
			const json_value *pSentence = json_array_get(pSentences, i);
			if(!pSentence || pSentence->type != json_array || json_array_length(pSentence) < 1)
				continue;
			const json_value *pChunk = json_array_get(pSentence, 0);
			if(!pChunk || pChunk->type != json_string)
				continue;
			str_append(aText, pChunk->u.string.ptr);
		}
		if(aText[0] == '\0')
		{
			str_copy(Out.m_Text, "Empty translation");
			return false;
		}

		const json_value *pLanguage = json_array_get(pObj, 2);
		if(pLanguage && pLanguage->type == json_string)
			str_copy(Out.m_Language, pLanguage->u.string.ptr);

		str_copy(Out.m_Text, aText);
		return true;
	}

protected:
	bool ParseResponse(CTranslateResponse &Out) override
	{
		json_value *pObj = m_pHttpRequest->ResultJson();
		bool Res = ParseResponseJson(pObj, Out);
		json_value_free(pObj);
		return Res;
	}

public:
	CTranslateBackendGoogle(IHttp &Http, const char *pText, const char *pTargetLang, const char *pName) :
		ITranslateBackendHttp(pName)
	{
		char aBody[4096];
		str_format(aBody, sizeof(aBody), "client=gtx&sl=auto&dt=t&tl=%s&q=", EncodeTarget(pTargetLang));

		UrlEncode(pText, aBody + strlen(aBody), sizeof(aBody) - strlen(aBody));

		const char *pEndpoint = g_Config.m_TcTranslateEndpoint[0] != '\0' ? g_Config.m_TcTranslateEndpoint : "https://translate.googleapis.com/translate_a/single";
		char aUrl[512];
		if(str_comp_nocase(g_Config.m_TcTranslateBackend, "googlegtx") == 0)
		{
			if(g_Config.m_TcTranslateEndpoint[0] == '\0')
			{
				if(g_Config.m_RcTranslateGoogleEndpoint == 0)
					pEndpoint = "https://translate.google.com/translate_a/single";
				else if(g_Config.m_RcTranslateGoogleEndpoint == 2)
					pEndpoint = "https://clients5.google.com/translate_a/single";
			}
			else if(!str_endswith(pEndpoint, "/translate_a/single"))
			{
				str_format(aUrl, sizeof(aUrl), "%s/translate_a/single", pEndpoint);
				pEndpoint = aUrl;
			}
		}
		CreateHttpRequestPost(Http, pEndpoint, aBody);
	}
};

class CTranslateBackendFtapi : public ITranslateBackendHttp
{
private:
	bool ParseResponseJson(const json_value *pObj, CTranslateResponse &Out)
	{
		if(!pObj)
		{
			str_copy(Out.m_Text, "Response is not JSON");
			return false;
		}

		if(pObj->type != json_object)
		{
			str_copy(Out.m_Text, "Response is not object");
			return false;
		}

		const json_value *pTranslatedText = json_object_get(pObj, "destination-text");
		if(pTranslatedText == &json_value_none)
		{
			str_copy(Out.m_Text, "No destination-text");
			return false;
		}
		if(pTranslatedText->type != json_string)
		{
			str_copy(Out.m_Text, "destination-text is not string");
			return false;
		}

		const json_value *pDetectedLanguage = json_object_get(pObj, "source-language");
		if(pDetectedLanguage == &json_value_none)
		{
			str_copy(Out.m_Text, "No source-language");
			return false;
		}
		if(pDetectedLanguage->type != json_string)
		{
			str_copy(Out.m_Text, "source-language is not string");
			return false;
		}

		str_copy(Out.m_Text, pTranslatedText->u.string.ptr);
		str_copy(Out.m_Language, pDetectedLanguage->u.string.ptr);

		return true;
	}

protected:
	bool ParseResponse(CTranslateResponse &Out) override
	{
		json_value *pObj = m_pHttpRequest->ResultJson();
		bool Res = ParseResponseJson(pObj, Out);
		json_value_free(pObj);
		return Res;
	}

public:
	const char *EncodeTarget(const char *pTarget) const override
	{
		if(!pTarget || pTarget[0] == '\0')
			return DefaultConfig::TcTranslateTarget;
		if(str_comp_nocase(pTarget, "zh") == 0)
			return "zh-cn";
		return pTarget;
	}
	CTranslateBackendFtapi(IHttp &Http, const char *pText, const char *pTargetLang, const char *pName) :
		ITranslateBackendHttp(pName)
	{
		char aBuf[4096];
		str_format(aBuf, sizeof(aBuf), "%s/translate?dl=%s&text=",
			g_Config.m_TcTranslateEndpoint[0] != '\0' ? g_Config.m_TcTranslateEndpoint : "https://ftapi.pythonanywhere.com",
			EncodeTarget(pTargetLang));

		UrlEncode(pText, aBuf + strlen(aBuf), sizeof(aBuf) - strlen(aBuf));

		CreateHttpRequest(Http, HttpGet(aBuf));
	}
};

class CTranslateBackendBing : public ITranslateBackendHttp
{
private:
	bool ParseResponseJson(const json_value *pObj, CTranslateResponse &Out)
	{
		if(!pObj)
		{
			str_copy(Out.m_Text, "Response is not JSON");
			return false;
		}

		if(pObj->type != json_array)
		{
			str_copy(Out.m_Text, "Response is not array");
			return false;
		}
		const json_value *pMainObj = json_array_get(pObj, 0);
		if(pMainObj->type != json_object)
		{
			str_copy(Out.m_Text, "pMainObj is not object");
			return false;
		}

		const json_value *pTransCategory = json_array_get(json_object_get(pMainObj, "translations"), 0);
		if(pTransCategory->type != json_object)
		{
			str_copy(Out.m_Text, "pTransCategory is not object");
			return false;
		}

		const json_value *pTranslatedText = json_object_get(pTransCategory, "text");
		if(pTranslatedText == &json_value_none)
		{
			str_copy(Out.m_Text, "No destination-text");
			return false;
		}
		if(pTranslatedText->type != json_string)
		{
			str_copy(Out.m_Text, "destination-text is not string");
			return false;
		}

		const json_value *pLangCategory = json_object_get(pMainObj, "detectedLanguage");
		if(pLangCategory->type != json_object)
		{
			str_copy(Out.m_Text, "detectedLanguage is not object");
			return false;
		}

		const json_value *pDetectedLanguage = json_object_get(pLangCategory, "language");
		if(pDetectedLanguage == &json_value_none)
		{
			str_copy(Out.m_Text, "No source-language");
			return false;
		}
		if(pDetectedLanguage->type != json_string)
		{
			str_copy(Out.m_Text, "source-language is not string");
			return false;
		}

		str_copy(Out.m_Text, pTranslatedText->u.string.ptr);
		str_copy(Out.m_Language, pDetectedLanguage->u.string.ptr);

		return true;
	}

protected:
	bool ParseResponse(CTranslateResponse &Out) override
	{
		json_value *pObj = m_pHttpRequest->ResultJson();
		bool Res = ParseResponseJson(pObj, Out);
		json_value_free(pObj);
		return Res;
	}

public:
	CTranslateBackendBing(IHttp &Http, const char *pText, const char *pTargetLang, const char *pName) :
		ITranslateBackendHttp(pName)
	{
		char aBuf[512];
		CJsonStringWriter Json = CJsonStringWriter();
		Json.BeginArray();
		Json.WriteStrValue(pText);
		Json.EndArray();
		str_format(aBuf, sizeof(aBuf), "%s/translate/translatetext?to=%s",
			g_Config.m_TcTranslateEndpoint[0] != '\0' ? g_Config.m_TcTranslateEndpoint : "https://edge.microsoft.com",
			EncodeTarget(pTargetLang));

		CreateHttpRequest(Http, HttpPostJson(aBuf, Json.GetOutputString().c_str()));
	}
};

class CTranslateBackendDDG : public ITranslateBackendHttp
{
private:
	bool ParseResponseJson(const json_value *pObj, CTranslateResponse &Out)
	{
		if(!pObj)
		{
			str_copy(Out.m_Text, "Response is not JSON");
			return false;
		}

		if(pObj->type != json_object)
		{
			str_copy(Out.m_Text, "Response is not object");
			return false;
		}

		const json_value *pTranslatedText = json_object_get(pObj, "translated");
		if(pTranslatedText == &json_value_none)
		{
			str_copy(Out.m_Text, "No destination-text");
			return false;
		}
		if(pTranslatedText->type != json_string)
		{
			str_copy(Out.m_Text, "destination-text is not string");
			return false;
		}

		const json_value *pDetectedLanguage = json_object_get(pObj, "detected_language");
		if(pDetectedLanguage == &json_value_none)
		{
			str_copy(Out.m_Text, "No source-language");
			return false;
		}
		if(pDetectedLanguage->type != json_string)
		{
			str_copy(Out.m_Text, "source-language is not string");
			return false;
		}

		str_copy(Out.m_Text, pTranslatedText->u.string.ptr);
		str_copy(Out.m_Language, pDetectedLanguage->u.string.ptr);

		return true;
	}

protected:
	bool ParseResponse(CTranslateResponse &Out) override
	{
		json_value *pObj = m_pHttpRequest->ResultJson();
		bool Res = ParseResponseJson(pObj, Out);
		json_value_free(pObj);
		return Res;
	}

public:
	CTranslateBackendDDG(IHttp &Http, const char *pText, const char *pVqd, const char *pTargetLang, const char *pName) :
		ITranslateBackendHttp(pName)
	{
		char aBuf[512];
		str_format(aBuf, sizeof(aBuf), "%s/translation.js?vqd=%s&query=translate&to=%s",
			g_Config.m_TcTranslateEndpoint[0] != '\0' ? g_Config.m_TcTranslateEndpoint : "https://duckduckgo.com",
			pVqd,
			EncodeTarget(pTargetLang));
		auto pRequest = HttpGet(aBuf);
		pRequest->HeaderString("User-Agent", "Mozilla/5.0 (Windows NT 10.0; Win64; x64; rv:132.0) Gecko/20100101 Firefox/132.0");
		pRequest->PostTextPlain(pText);
		CreateHttpRequest(Http, std::move(pRequest));
	}
};

const std::array<STranslateBackendInfo, 6> g_aTranslateBackends = {{
	{"google", "Google"},
	{"libretranslate", "LibreTranslate"},
	{"ftapi", "FreeTranslateAPI"},
	{"fedilab", "Fedilab"},
	{"bing", "Bing"},
	{"duckduckgo", "DuckDuckGo"},
}};

static std::unique_ptr<ITranslateBackend> CreateTranslateBackend(IHttp &Http, const char *pText, const char *pTargetLang, CRClient &RClient)
{
	const char *pValue = g_Config.m_TcTranslateBackend;
	if(str_comp_nocase(pValue, "googlegtx") == 0)
		pValue = "google";

	for(const STranslateBackendInfo &Backend : g_aTranslateBackends)
	{
		if(str_comp_nocase(pValue, Backend.m_pValue) != 0)
			continue;
		if(str_comp_nocase(Backend.m_pValue, "libretranslate") == 0)
			return std::make_unique<CTranslateBackendLibretranslate>(Http, pText, pTargetLang, Backend.m_pName);
		if(str_comp_nocase(Backend.m_pValue, "google") == 0)
			return std::make_unique<CTranslateBackendGoogle>(Http, pText, pTargetLang, Backend.m_pName);
		if(str_comp_nocase(Backend.m_pValue, "ftapi") == 0)
			return std::make_unique<CTranslateBackendFtapi>(Http, pText, pTargetLang, Backend.m_pName);
		if(str_comp_nocase(Backend.m_pValue, "fedilab") == 0)
			return std::make_unique<CTranslateBackendLibretranslate>(Http, pText, pTargetLang, Backend.m_pName, true);
		if(str_comp_nocase(Backend.m_pValue, "bing") == 0)
			return std::make_unique<CTranslateBackendBing>(Http, pText, pTargetLang, Backend.m_pName);
		if(str_comp_nocase(Backend.m_pValue, "duckduckgo") == 0)
			return std::make_unique<CTranslateBackendDDG>(Http, pText, RClient.GetDDGVqd(), pTargetLang, Backend.m_pName);
	}
	return nullptr;
}

void CTranslate::ConTranslate(IConsole::IResult *pResult, void *pUserData)
{
	const char *pName;
	if(pResult->NumArguments() == 0)
		pName = nullptr;
	else
		pName = pResult->GetString(0);

	CTranslate *pThis = static_cast<CTranslate *>(pUserData);
	pThis->Translate(pName);
}

void CTranslate::ConTranslateId(IConsole::IResult *pResult, void *pUserData)
{
	CTranslate *pThis = static_cast<CTranslate *>(pUserData);
	pThis->Translate(pResult->GetInteger(0));
}

void CTranslate::OnConsoleInit()
{
	Console()->Register("translate", "?r[name]", CFGFLAG_CLIENT, ConTranslate, this, "Translate last message (of a given name)");
	Console()->Register("translate_id", "v[id]", CFGFLAG_CLIENT, ConTranslateId, this, "Translate last message of the person with this id");
}

void CTranslate::Translate(int Id, bool ShowProgress)
{
	if(Id < 0 || Id >= (int)std::size(GameClient()->m_aClients))
	{
		GameClient()->m_Chat.Echo("Not a valid ID");
		return;
	}
	const auto &Player = GameClient()->m_aClients[Id];
	if(!Player.m_Active)
	{
		GameClient()->m_Chat.Echo("ID not connected");
		return;
	}
	Translate(Player.m_aName, ShowProgress);
}

void CTranslate::Translate(const char *pName, bool ShowProgress)
{
	CChat::CLine *pLineBest = nullptr;
	if(GameClient()->m_Chat.m_aLines[GameClient()->m_Chat.m_CurrentLine].m_Initialized)
	{
		int ScoreBest = -1;
		for(int i = 0; i < CChat::MAX_LINES; i++)
		{
			CChat::CLine *pLine = &GameClient()->m_Chat.m_aLines[((GameClient()->m_Chat.m_CurrentLine - i) + CChat::MAX_LINES) % CChat::MAX_LINES];
			if(!pLine->m_Initialized || pLine->m_pTranslateResponse != nullptr)
				continue;
			if(pLine->m_ClientId == CChat::CLIENT_MSG)
				continue;
			if(pLine->m_ClientId >= 0 && (pLine->m_ClientId == GameClient()->m_aLocalIds[0] || pLine->m_ClientId == GameClient()->m_aLocalIds[1]))
				continue;
			int Score = 0;
			if(pName)
			{
				if(pLine->m_ClientId == CChat::SERVER_MSG)
					continue;
				if(str_comp(pLine->m_aName, pName) == 0)
					Score = 2;
				else if(str_comp_nocase(pLine->m_aName, pName) == 0)
					Score = 1;
				else
					continue;
			}
			if(Score > ScoreBest)
			{
				ScoreBest = Score;
				pLineBest = pLine;
			}
		}
	}
	if(!pLineBest || pLineBest->m_aText[0] == '\0')
	{
		GameClient()->m_Chat.Echo("No message to translate");
		return;
	}

	Translate(*pLineBest, ShowProgress);
}

static const char *SkipNamePrefix(const char *pText)
{
	const char *pColon = str_find(pText, ": ");
	if(pColon && pColon != pText && pColon - pText < MAX_NAME_LENGTH && pColon[2] != '\0')
		return pColon + 2;
	return pText;
}

void CTranslate::Translate(CChat::CLine &Line, bool ShowProgress)
{
	if(m_vJobs.size() > 15)
	{
		return;
	}

	CTranslateJob Job;
	Job.m_pLine = &Line;
	Job.m_pTranslateResponse = std::make_shared<CTranslateResponse>();
	const char *pText = SkipNamePrefix(Line.m_aText);
	str_copy(Job.m_aTextPrefix, Line.m_aText, pText - Line.m_aText + 1);
	Job.m_pBackend = CreateTranslateBackend(*Http(), pText, g_Config.m_TcTranslateTarget, GameClient()->m_RClient);
	if(!Job.m_pBackend)
	{
		GameClient()->m_Chat.Echo("Invalid translate backend");
		return;
	}

	Job.m_pLine->m_pTranslateResponse = Job.m_pTranslateResponse;
	if(ShowProgress)
	{
		str_format(Job.m_pTranslateResponse->m_Text, sizeof(Job.m_pTranslateResponse->m_Text), TCLocalize("%s translating to %s", "translate"), Job.m_pBackend->Name(), g_Config.m_TcTranslateTarget);
		Job.m_pLine->m_Time = time();
	}
	else
	{
		Job.m_pTranslateResponse->m_Text[0] = '\0';
	}

	m_vJobs.emplace_back(std::move(Job));

	if(ShowProgress)
		GameClient()->m_Chat.RebuildChat();
}

static void RestorePrefix(CTranslateResponse &Response, const char *pPrefix)
{
	if(pPrefix[0] == '\0')
		return;
	char aText[sizeof(Response.m_Text)];
	str_format(aText, sizeof(aText), "%s%s", pPrefix, Response.m_Text);
	str_copy(Response.m_Text, aText);
}

void CTranslate::OnRender()
{
	const auto Time = time();
	auto ForEach = [&](CTranslateJob &Job) {
		if(Job.m_IsOutgoing)
		{
			const std::optional<bool> Done = Job.m_pBackend->Update(*Job.m_pTranslateResponse);
			if(!Done.has_value())
				return false; // Keep ongoing tasks
			const char *pResult = str_utf8_skip_whitespaces(Job.m_pTranslateResponse->m_Text);
			if(*Done && *pResult != '\0' && (*pResult != '/' || Job.m_aTextPrefix[0] != '\0'))
			{
				RestorePrefix(*Job.m_pTranslateResponse, Job.m_aTextPrefix);
				GameClient()->m_Chat.SendChat(Job.m_OutgoingTeam, Job.m_pTranslateResponse->m_Text);
			}
			else
			{
				char aBuf[sizeof(Job.m_pTranslateResponse->m_Text) + 64];
				str_format(aBuf, sizeof(aBuf), TCLocalize("Translating your message failed, sending it untranslated: %s", "translate"), Job.m_pTranslateResponse->m_Text);
				GameClient()->m_Chat.Echo(aBuf);
				GameClient()->m_Chat.SendChat(Job.m_OutgoingTeam, Job.m_aOutgoingOriginalText);
			}
			return true;
		}
		if(Job.m_pLine->m_pTranslateResponse != Job.m_pTranslateResponse)
			return true; // Not the same line anymore
		const std::optional<bool> Done = Job.m_pBackend->Update(*Job.m_pTranslateResponse);
		if(!Done.has_value())
			return false; // Keep ongoing tasks
		if(*Done)
		{
			RestorePrefix(*Job.m_pTranslateResponse, Job.m_aTextPrefix);
			if(str_comp_nocase(Job.m_pLine->m_aText, Job.m_pTranslateResponse->m_Text) == 0) // Check for no translation difference
				Job.m_pTranslateResponse->m_Text[0] = '\0';
		}
		else
		{
			char aBuf[sizeof(Job.m_pTranslateResponse->m_Text)];
			str_format(aBuf, sizeof(aBuf), TCLocalize("%s to %s failed: %s", "translate"), Job.m_pBackend->Name(), g_Config.m_TcTranslateTarget, Job.m_pTranslateResponse->m_Text);
			Job.m_pTranslateResponse->m_Error = true;
			str_copy(Job.m_pTranslateResponse->m_Text, aBuf);
		}
		Job.m_pLine->m_Time = Time;
		GameClient()->m_Chat.RebuildChat();
		return true;
	};
	m_vJobs.erase(std::remove_if(m_vJobs.begin(), m_vJobs.end(), ForEach), m_vJobs.end());
}

void CTranslate::AutoTranslate(CChat::CLine &Line)
{
	if(!g_Config.m_TcTranslateAuto)
		return;
	if(Line.m_ClientId == CChat::CLIENT_MSG || (!g_Config.m_RcTranslateServerMessages && Line.m_ClientId == CChat::SERVER_MSG))
		return;
	for(const int Id : GameClient()->m_aLocalIds)
	{
		if(Id >= 0 && Id == Line.m_ClientId)
			return;
	}
	Translate(Line, false);
}

static const char *SkipWhisperTarget(const CGameClient &GameClient, const char *pName)
{
	pName = str_skip_whitespaces_const(pName);
	if(*pName != '"')
	{
		// The server accepts unquoted names with spaces and uses the first complete match.
		const char *pEnd = nullptr;
		for(const auto &Client : GameClient.m_aClients)
		{
			if(!Client.m_Active)
				continue;
			const char *pRest = str_startswith(pName, Client.m_aName);
			if(pRest && *pRest == ' ' && (!pEnd || pRest < pEnd))
				pEnd = pRest;
		}
		return pEnd;
	}

	// Quoted player names may contain escaped quotes and backslashes.
	for(const char *p = pName + 1; *p; ++p)
	{
		if(*p == '"')
			return p + 1;
		if(*p == '\\' && (p[1] == '"' || p[1] == '\\'))
			++p;
	}
	return nullptr;
}

bool CTranslate::ChatDoTranslateOutgoing(int Team, const char *pText)
{
	if(!g_Config.m_RcTranslateSend || pText[0] == '.' || *str_utf8_skip_whitespaces(pText) == '\0')
		return false;

	const char *pBody = SkipNamePrefix(pText);
	if(pText[0] == '/')
	{
		const char *pName = str_startswith_nocase(pText, "/w ");
		if(!pName)
			pName = str_startswith_nocase(pText, "/whisper ");
		if(!pName)
			return false;
		const char *pEnd = SkipWhisperTarget(*GameClient(), pName);
		if(!pEnd || *pEnd != ' ')
			return false;
		pBody = str_skip_whitespaces_const(pEnd);
	}

	if(*str_utf8_skip_whitespaces(pBody) == '\0')
		return false;

	if(m_vJobs.size() > 15)
	{
		return false;
	}

	CTranslateJob Job;
	Job.m_IsOutgoing = true;
	Job.m_OutgoingTeam = Team;
	str_copy(Job.m_aOutgoingOriginalText, pText);
	str_copy(Job.m_aTextPrefix, pText, pBody - pText + 1);
	Job.m_pTranslateResponse = std::make_shared<CTranslateResponse>();

	Job.m_pBackend = CreateTranslateBackend(*Http(), pBody, g_Config.m_RcTranslateSendTarget, GameClient()->m_RClient);
	if(!Job.m_pBackend)
	{
		GameClient()->m_Chat.Echo("Invalid translate backend");
		return false;
	}

	m_vJobs.emplace_back(std::move(Job));
	return true;
}
