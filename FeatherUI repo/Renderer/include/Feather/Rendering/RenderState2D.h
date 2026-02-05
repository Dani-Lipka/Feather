#pragma once

#include "ErrorCodes.h"
#include "Feather/Core/Result.h"

namespace Feather::Rendering
{
	class RenderState2D
	{
		virtual Core::FResult<void, RendererError> Create() = 0;
	};

}