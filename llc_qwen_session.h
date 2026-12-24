#pragma once
#include "llc_model.h"
#include "llc_qwen.h"
#include "llc_file.h"
#include "llc_string_compose.h"

// A reusable in-process Qwen session. The caller owns scheduling and UI state.
struct SQwenSession {
	::llc::SModel<::llc::u0_t, ::llc::f2_t, ::llc::SGGUFModelTensorInfo> Model = {};
	::llc::SQwen35Config Config = {};
	::llc::SQwen35State State = {};
	::llc::SQwen35Workspace Workspace = {};
	::llc::SGGUFTokenizer Tokenizer = {};
	::llc::u3_t EndMessageToken = (::llc::u3_t)-1;
};

inline ::llc::err_t qwenSessionLoad(SQwenSession & session, ::llc::vcst_t modelPath) {
	if_fail_fe(::llc::loadGGUFModel(modelPath, session.Model));
	if_fail_fe(::llc::loadQwen35ConfigFromModel(session.Model, session.Config));
	if_true_fe(0 == session.Model.Weights.size());
	cnst ::llc::view<cnst ::llc::u0_t> modelBytes = {session.Model.Weights[0].begin(), session.Model.Weights[0].size()};
	if_fail_fe(session.Tokenizer.Load(modelBytes));
	if_fail_fe(session.Tokenizer.FindToken("<|im_end|>", session.EndMessageToken));
	cnst ::llc::u2_t candidates[] = {8192, 4096, 2048, 1024, 512, 256, 128, 64, 32, 16, 8, 4, 2, 1};
	::llc::err_t lastFailure = -1;
	bool initialized = false;
	for(cnst ::llc::u2_t capacity : candidates) {
		if(capacity > session.Config.ContextSize)
			continue;
		try { lastFailure = ::llc::qwen35InitializeStateFromModel(session.Model, session.Config, capacity, session.State); }
		catch(...) { lastFailure = -1; }
		if(!::llc::failed(lastFailure)) { initialized = true; break; }
	}
	if(!initialized)
		rtrn lastFailure;
	rtrn ::llc::qwen35InitializeWorkspaceFromModel(session.Model, session.Config, session.State, session.Workspace);
}

inline ::llc::err_t qwenSessionClear(SQwenSession & session) {
	if_fail_fe(session.State.Storage.enumerate([](::llc::u2_t, ::llc::apod<::llc::f2_t> & chunk) -> ::llc::err_t {
		return chunk.enumerate([](::llc::u2_t, ::llc::f2_t & value) -> ::llc::err_t { value = 0; return 0; });
	}));
	session.State.Position = 0;
	rtrn 0;
}

inline ::llc::err_t qwenSessionGenerate(SQwenSession & session, ::llc::vcst_t userText, ::llc::string & output) {
	::llc::string promptText = {};
	if(session.State.Position)
		if_fail_fe(::llc::append_strings(promptText, "<|im_end|>\n"));
	if_fail_fe(::llc::append_strings(promptText, "<|im_start|>user\n", userText, "<|im_end|>\n<|im_start|>assistant\n"));
	::llc::au3_t promptTokens = {}, generatedTokens = {};
	if_fail_fe(::llc::qwenEncode(session.Tokenizer, promptText, promptTokens));
	cnst ::llc::view<cnst ::llc::u3_t> prompt = {promptTokens.begin(), promptTokens.size()};
	if_fail_fe(::llc::qwen35GenerateTokensFromModel(session.Model, session.Config, session.State, session.Workspace, prompt, 256, generatedTokens, session.EndMessageToken));
	::llc::u2_t responseCount = generatedTokens.size();
	if(responseCount && generatedTokens[responseCount - 1] == session.EndMessageToken)
		--responseCount;
	cnst ::llc::view<cnst ::llc::u3_t> responseTokens = {generatedTokens.begin(), responseCount};
	rtrn session.Tokenizer.DecodeGPT2(responseTokens, output);
}
