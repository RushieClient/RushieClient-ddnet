#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_TRANSLATE_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_TRANSLATE_H

#include <game/client/component.h>
#include <game/client/components/chat.h>

#include <array>
#include <memory>
#include <optional>
#include <vector>

class CTranslate;

class ITranslateBackend
{
public:
	explicit ITranslateBackend(const char *pName) :
		m_pName(pName) {}
	virtual ~ITranslateBackend() = default;
	virtual const char *EncodeTarget(const char *pTarget) const;
	virtual bool CompareTargets(const char *pA, const char *pB) const;
	const char *Name() const { return m_pName; }
	virtual std::optional<bool> Update(CTranslateResponse &Out) = 0;

private:
	const char *m_pName;
};

struct STranslateBackendInfo
{
	const char *m_pValue;
	const char *m_pName;
};

extern const std::array<STranslateBackendInfo, 6> g_aTranslateBackends;

class CTranslate : public CComponent
{
	class CTranslateJob
	{
	public:
		std::unique_ptr<ITranslateBackend> m_pBackend = nullptr;
		CChat::CLine *m_pLine = nullptr;
		std::shared_ptr<CTranslateResponse> m_pTranslateResponse = nullptr;
		bool m_IsOutgoing = false;
		int m_OutgoingTeam = 0;
		char m_aOutgoingOriginalText[MAX_CHAT_LENGTH] = "";
		char m_aTextPrefix[MAX_CHAT_LENGTH] = "";
	};
	std::vector<CTranslateJob> m_vJobs;

	static void ConTranslate(IConsole::IResult *pResult, void *pUserData);
	static void ConTranslateId(IConsole::IResult *pResult, void *pUserData);

public:
	int Sizeof() const override { return sizeof(*this); }

	void OnConsoleInit() override;
	void OnRender() override;
	void OnReset() override { m_vJobs.clear(); }

	void Translate(int Id, bool ShowProgress = true);
	void Translate(const char *pName, bool ShowProgress = true);
	void Translate(CChat::CLine &Line, bool ShowProgress = true);

	void AutoTranslate(CChat::CLine &Line);

	bool ChatDoTranslateOutgoing(int Team, const char *pText);
};

#endif
