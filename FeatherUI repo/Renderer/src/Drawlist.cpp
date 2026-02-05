#include "Feather/Rendering/Drawlist.h"

using namespace Feather;
using namespace Feather::Rendering::Graphics2D;

static inline Vec2 SafeNormal(Vec2 v)
{
    const float d2 = v.X * v.X + v.Y * v.Y;

    if (d2 > 0.000001f)
    {
        const float inv = 1.0f / sqrtf(d2);
        return { v.X * inv, v.Y * inv };
    }

    return {};
}

static inline Vec2 FixNormal(Vec2 n)
{
    const float d2 = n.X * n.X + n.Y * n.Y;

    if (d2 > 0.000001f)
    {
        float inv = 1.0f / d2;
        if (inv > 100.0f) 
            inv = 100.0f;
        
        return { n.X * inv, n.Y * inv };
    }

    return {};
}

Drawlist::~Drawlist()
{
	//m_DrawCommands.clear();
	//m_IndexBuffer.clear();
	//m_VertexBuffer.clear();
}

void Drawlist::Clear()
{
    m_DrawCommands.resize(0);
    m_IndexBuffer.resize(0);
    m_VertexBuffer.resize(0);
    m_VertexCurrentIndex = 0;
    m_IndexWritePtr = nullptr;
    m_VertexWritePtr = nullptr;
    m_ClippingRectStack.clear();
    m_TextureHandleStack.clear();

    m_SharedData->ViewportSize = {};
    AddDrawCommand();
}

#define COL32_A_MASK     0xFF000000

void Drawlist::AddLine(Vec2 pos1, Vec2 pos2, float thickness, Color col, bool enableAA)
{
    if (thickness <= 0.0f || (col.Value & COL32_A_MASK) == 0 || pos1 == pos2)
        return;

    const Vec2 opaqueUV = m_SharedData->FontAlasWhitePixelUV;
    const float aaSize = 1.0f;
    const bool thickLine = thickness > aaSize;
    thickness = std::max(thickness, 1.0f);

    pos1 += Vec2{ 0.5f, 0.5f };
    pos2 += Vec2{ 0.5f, 0.5f };

    Vec2 dir{ pos2 - pos1 };
    const Vec2 normal{ SafeNormal({ dir.Y, -dir.X }) };

    const uint32_t colCenter = col.Value;
    const uint32_t colFade = col.Value & ~COL32_A_MASK;

    if (!enableAA)
    {
        const Vec2 offset{ normal * (thickness * 0.5f) };

        Reserve(4, 6);

        m_VertexWritePtr[0] = { pos1 + offset, opaqueUV, colCenter };
        m_VertexWritePtr[1] = { pos2 + offset, opaqueUV, colCenter };
        m_VertexWritePtr[2] = { pos2 - offset, opaqueUV, colCenter };
        m_VertexWritePtr[3] = { pos1 - offset, opaqueUV, colCenter };
        m_VertexWritePtr += 4;

        const VertexIndex idx = static_cast<VertexIndex>(m_VertexCurrentIndex);
        m_IndexWritePtr[0] = idx; m_IndexWritePtr[1] = idx + 1; m_IndexWritePtr[2] = idx + 2;
        m_IndexWritePtr[3] = idx; m_IndexWritePtr[4] = idx + 2; m_IndexWritePtr[5] = idx + 3;
        m_IndexWritePtr += 6;

        m_VertexCurrentIndex += 4;
        return;
    }

    const Vec2 dm{ FixNormal(normal) };

    if (!thickLine)
    {
        const Vec2 offset{ normal * aaSize };
        const Vec2 dmOffset{ dm * aaSize };

        Reserve(6, 12);
        
        m_VertexWritePtr[0] = { pos1, opaqueUV, colCenter };
        m_VertexWritePtr[1] = { pos1 + offset, opaqueUV, colFade };
        m_VertexWritePtr[2] = { pos1 - offset, opaqueUV, colFade };
        m_VertexWritePtr[3] = { pos2, opaqueUV, colCenter };
        m_VertexWritePtr[4] = { pos2 + dmOffset, opaqueUV, colFade };
        m_VertexWritePtr[5] = { pos2 - dmOffset, opaqueUV, colFade };
        m_VertexWritePtr += 6;

        const VertexIndex idx = static_cast<VertexIndex>(m_VertexCurrentIndex);
        m_IndexWritePtr[0] = idx + 3; m_IndexWritePtr[1] = idx + 0; m_IndexWritePtr[2] = idx + 2;
        m_IndexWritePtr[3] = idx + 2; m_IndexWritePtr[4] = idx + 5; m_IndexWritePtr[5] = idx + 3;
        m_IndexWritePtr[6] = idx + 4; m_IndexWritePtr[7] = idx + 1; m_IndexWritePtr[8] = idx + 0;
        m_IndexWritePtr[9] = idx + 0; m_IndexWritePtr[10] = idx + 3; m_IndexWritePtr[11] = idx + 4;
        m_IndexWritePtr += 12;

        m_VertexCurrentIndex += 6;
    }
    else
    {
        const float halfInner = (thickness - aaSize) * 0.5f;
        const Vec2 outer{ normal * (halfInner + aaSize) };
        const Vec2 inner{ normal * halfInner };
        const Vec2 dmOuter{ dm * (halfInner + aaSize) };
        const Vec2 dmInner{ dm * halfInner };

        Reserve(8, 18);

        m_VertexWritePtr[0] = { pos1 + outer, opaqueUV, colFade };
        m_VertexWritePtr[1] = { pos1 + inner, opaqueUV, colCenter };
        m_VertexWritePtr[2] = { pos1 - inner, opaqueUV, colCenter };
        m_VertexWritePtr[3] = { pos1 - outer, opaqueUV, colFade };
        m_VertexWritePtr[4] = { pos2 + dmOuter, opaqueUV, colFade };
        m_VertexWritePtr[5] = { pos2 + dmInner, opaqueUV, colCenter };
        m_VertexWritePtr[6] = { pos2 - dmInner, opaqueUV, colCenter };
        m_VertexWritePtr[7] = { pos2 - dmOuter, opaqueUV, colFade };
        m_VertexWritePtr += 8;

        const VertexIndex idx = static_cast<VertexIndex>(m_VertexCurrentIndex);
        m_IndexWritePtr[0] = idx + 5;  m_IndexWritePtr[1] = idx + 1;  m_IndexWritePtr[2] = idx + 2;
        m_IndexWritePtr[3] = idx + 2;  m_IndexWritePtr[4] = idx + 6;  m_IndexWritePtr[5] = idx + 5;
        m_IndexWritePtr[6] = idx + 5;  m_IndexWritePtr[7] = idx + 1;  m_IndexWritePtr[8] = idx + 0;
        m_IndexWritePtr[9] = idx + 0;  m_IndexWritePtr[10] = idx + 4; m_IndexWritePtr[11] = idx + 5;
        m_IndexWritePtr[12] = idx + 6; m_IndexWritePtr[13] = idx + 2; m_IndexWritePtr[14] = idx + 3;
        m_IndexWritePtr[15] = idx + 3; m_IndexWritePtr[16] = idx + 7; m_IndexWritePtr[17] = idx + 6;
        m_IndexWritePtr += 18;

        m_VertexCurrentIndex += 8;
    }
}

void Drawlist::AddRectangle(Vec2 topLeft, Vec2 botRight, float thickness, Color col)
{
    const Vec2f topRight{ botRight.X, topLeft.Y };
    const Vec2f botLeft{ topLeft.X, botRight.Y };

    // we could use filled rects (less verts) 
    AddLine(topLeft, topRight, thickness, col);
    AddLine(topRight, botRight, thickness, col);
    AddLine(botLeft, botRight, thickness, col);
    AddLine(topLeft, botLeft, thickness, col);
}

void Drawlist::AddFilledRectangle(Vec2 topLeft, Vec2 botRight, Color col)
{
    Reserve(4, 6);
    const Vec2 uv{ m_SharedData->FontAlasWhitePixelUV };

    m_VertexWritePtr[0].Pos = topLeft; m_VertexWritePtr[0].UV = uv; m_VertexWritePtr[0].Color = col;
    m_VertexWritePtr[1].Pos = { botRight.X, topLeft.Y }; m_VertexWritePtr[1].UV = uv; m_VertexWritePtr[1].Color = col;
    m_VertexWritePtr[2].Pos = botRight; m_VertexWritePtr[2].UV = uv; m_VertexWritePtr[2].Color = col;
    m_VertexWritePtr[3].Pos = { topLeft.X, botRight.Y }; m_VertexWritePtr[3].UV = uv; m_VertexWritePtr[3].Color = col;
    m_VertexWritePtr += 4;

    const VertexIndex idx = static_cast<VertexIndex>(m_VertexCurrentIndex);
    m_IndexWritePtr[0] = idx; m_IndexWritePtr[1] = idx + 1; m_IndexWritePtr[2] = idx + 2;
    m_IndexWritePtr[3] = idx; m_IndexWritePtr[4] = idx + 2; m_IndexWritePtr[5] = idx + 3;
    m_IndexWritePtr += 6;

    m_VertexCurrentIndex += 4;
}

void Drawlist::AddTriangle(Vec2 pos1, Vec2 pos2, Vec2 pos3, Color col)
{
    Reserve(3, 3);
    const Vec2 uv{ m_SharedData->FontAlasWhitePixelUV };

    m_VertexWritePtr[0].Pos = pos1; m_VertexWritePtr[0].UV = uv; m_VertexWritePtr[0].Color = col;
    m_VertexWritePtr[1].Pos = pos2; m_VertexWritePtr[1].UV = uv; m_VertexWritePtr[1].Color = col;
    m_VertexWritePtr[2].Pos = pos3; m_VertexWritePtr[2].UV = uv; m_VertexWritePtr[2].Color = col;
    m_VertexWritePtr += 3;

    const VertexIndex idx = static_cast<VertexIndex>(m_VertexCurrentIndex);
    m_IndexWritePtr[0] = idx; m_IndexWritePtr[1] = idx + 1; m_IndexWritePtr[2] = idx + 2;
    m_IndexWritePtr += 3;

    m_VertexCurrentIndex += 3;
}

void Drawlist::AddGradient(Vec2 topLeft, Vec2 botRight, Gradient type, Color lt, Color lb, Color rt, Color rb)
{
    Reserve(4, 6);
    const Vec2f uv(m_SharedData->FontAlasWhitePixelUV);

    m_VertexWritePtr[0].Pos = topLeft; m_VertexWritePtr[0].UV = uv; m_VertexWritePtr[0].Color = lt;
    m_VertexWritePtr[1].Pos = { botRight.X, topLeft.Y }; m_VertexWritePtr[1].UV = uv; m_VertexWritePtr[1].Color = rt != Color() ? rt : (type ? lb : lt);
    m_VertexWritePtr[2].Pos = botRight; m_VertexWritePtr[2].UV = uv; m_VertexWritePtr[2].Color = rb != Color() ? rb : lb;
    m_VertexWritePtr[3].Pos = { topLeft.X, botRight.Y }; m_VertexWritePtr[3].UV = uv; m_VertexWritePtr[3].Color = rt != Color() || rb != Color() ? lb : (type ? lt : lb);
    m_VertexWritePtr += 4;

    const VertexIndex idx = static_cast<VertexIndex>(m_VertexCurrentIndex);
    m_IndexWritePtr[0] = idx; m_IndexWritePtr[1] = idx + 1; m_IndexWritePtr[2] = idx + 2;
    m_IndexWritePtr[3] = idx; m_IndexWritePtr[4] = idx + 2; m_IndexWritePtr[5] = idx + 3;
    m_IndexWritePtr += 6;

    m_VertexCurrentIndex += 4;
}

void Drawlist::AddImage(const Texture2D& texture, Vec2 topLeft, Vec2 botRight, Color col, Rect uv)
{
    //TODO: Get Texture From Resource Manager textureCache
    /*
    auto texture = 0;
	void* srvHandle = texture->GetBackendHandle();
    const bool pushTextureSrv = texture->GetBackendHandle() != m_CommandHeader.Texture;
    */
    const bool pushTextureSrv = false;
	void* srvHandle = texture.GetShaderResourceViewUnsafe();
    if (pushTextureSrv)
        PushTexture(srvHandle);

    Reserve(4, 6);

    m_VertexWritePtr[0].Pos = topLeft; m_VertexWritePtr[0].UV = uv.Min; m_VertexWritePtr[0].Color = col;
    m_VertexWritePtr[1].Pos = { botRight.X, topLeft.Y }; m_VertexWritePtr[1].UV = { uv.Max.X, uv.Min.Y }; m_VertexWritePtr[1].Color = col;
    m_VertexWritePtr[2].Pos = botRight; m_VertexWritePtr[2].UV = uv.Max; m_VertexWritePtr[2].Color = col;
    m_VertexWritePtr[3].Pos = { topLeft.X, botRight.Y }; m_VertexWritePtr[3].UV = { uv.Min.X, uv.Max.Y }; m_VertexWritePtr[3].Color = col;
    m_VertexWritePtr += 4;

    const VertexIndex idx = static_cast<VertexIndex>(m_VertexCurrentIndex);
    m_IndexWritePtr[0] = idx; m_IndexWritePtr[1] = idx + 1; m_IndexWritePtr[2] = idx + 2;
    m_IndexWritePtr[3] = idx; m_IndexWritePtr[4] = idx + 2; m_IndexWritePtr[5] = idx + 3;
    m_IndexWritePtr += 6;

    m_VertexCurrentIndex += 4;

    if (pushTextureSrv)
        PopTexture();
}

void Drawlist::PushClipRect(Vec2 topLeft, Vec2 botRight)
{
    Rect cr{ topLeft, botRight };
    cr.Max.X = std::max(cr.Min.X, cr.Max.X);
    cr.Max.Y = std::max(cr.Min.Y, cr.Max.Y);

    m_ClippingRectStack.push_back(cr);
    m_CommandHeader.ClippingRect = cr;
    ClipRectChange();
}

void Drawlist::PopClipRect()
{
    m_ClippingRectStack.pop_back();
    m_CommandHeader.ClippingRect = (m_ClippingRectStack.size() == 0) ? Rect{ {0, 0}, m_SharedData->ViewportSize } : m_ClippingRectStack.back();
    ClipRectChange();
}

void Drawlist::PushTexture(void* texture)
{
    m_TextureHandleStack.push_back(texture);
    m_CommandHeader.Texture = texture;
    TextureChange();
}

void Drawlist::PopTexture()
{
    m_TextureHandleStack.pop_back();
    m_CommandHeader.Texture = (m_TextureHandleStack.size() == 0) ? nullptr : m_TextureHandleStack.back();
    TextureChange();
}

void Drawlist::AddDrawCommand()
{
    const DrawCommand drawCmd {
        .ClippingRect = m_CommandHeader.ClippingRect,
        .Texture = m_CommandHeader.Texture,
        .VertexOffset = m_CommandHeader.VertexOffset,
        .IndexOffset = (uint32_t)m_IndexBuffer.size()
    };

    m_DrawCommands.push_back(drawCmd);
}

#define DrawCommand_HeaderSize (offsetof(DrawCommand, VertexOffset) + sizeof(unsigned int))
#define DrawCommand_HeaderCompare(CMD_LHS, CMD_RHS) (memcmp(CMD_LHS, CMD_RHS, DrawCommand_HeaderSize))   
#define DrawCommand_AreSequentialIdxOffset(CMD_0, CMD_1) (CMD_0->IndexOffset + CMD_0->ElementCount == CMD_1->IndexOffset)

void Drawlist::ClipRectChange()
{
    DrawCommand* currCmd = &m_DrawCommands.back();
    if (currCmd->ElementCount != 0 && memcmp(&currCmd->ClippingRect, &m_CommandHeader.ClippingRect, sizeof(Rect)) != 0)
    {
        AddDrawCommand();
        return;
    }

    DrawCommand* prevCmd = currCmd - 1;
    if (currCmd->ElementCount == 0 && m_DrawCommands.size() > 1 
        && DrawCommand_HeaderCompare(&m_CommandHeader, prevCmd) == 0 
        && DrawCommand_AreSequentialIdxOffset(prevCmd, currCmd))
    {
        m_DrawCommands.pop_back();
        return;
    }

    currCmd->ClippingRect = m_CommandHeader.ClippingRect;
}

void Drawlist::TextureChange()
{
    DrawCommand* currCmd = &m_DrawCommands.back();
    if (currCmd->ElementCount != 0 && currCmd->Texture != m_CommandHeader.Texture)
    {
        AddDrawCommand();
        return;
    }

    DrawCommand* prevCmd = currCmd - 1;
    if (currCmd->ElementCount == 0 && m_DrawCommands.size() > 1 
        && DrawCommand_HeaderCompare(&m_CommandHeader, prevCmd) == 0 
        && DrawCommand_AreSequentialIdxOffset(prevCmd, currCmd))
    {
        m_DrawCommands.pop_back();
        return;
    }

    currCmd->Texture = m_CommandHeader.Texture;
}

void Drawlist::Reserve(uint32_t vertexCount, uint32_t indexCount)
{
    if (sizeof(VertexIndex) == 2 && (m_VertexCurrentIndex + vertexCount >= (1 << 16)))
    {
        m_CommandHeader.VertexOffset = (uint32_t)m_VertexBuffer.size();
        m_VertexCurrentIndex = 0;
        DrawCommand* currentCmd = &m_DrawCommands.back();
        if (currentCmd->ElementCount != 0)
        {
            AddDrawCommand();
            return;
        }
        currentCmd->VertexOffset = m_CommandHeader.VertexOffset;
    }

    DrawCommand* drawCmd = &m_DrawCommands.back();
    drawCmd->ElementCount += indexCount;

    size_t vtx_buffer_old_size = m_VertexBuffer.size();
    m_VertexBuffer.resize(vtx_buffer_old_size + vertexCount);
    m_VertexWritePtr = m_VertexBuffer.data() + vtx_buffer_old_size;

    size_t idx_buffer_old_size = m_IndexBuffer.size();
    m_IndexBuffer.resize(idx_buffer_old_size + indexCount);
    m_IndexWritePtr = m_IndexBuffer.data() + idx_buffer_old_size;
}

/*
if (thickness <= 0.0f || (col.Value & COL32_A_MASK) == 0 || (pos1.x == pos2.x && pos1.y == pos2.y))
    return;

const float fringeScale = 1.0f;
const bool thickLine = (thickness > fringeScale);
const Vec2f opaqueUv(m_SharedData->FontAlasWhitePixelUV);

const Vec2f p1 = pos1 + Vec2f(0.5f, 0.5f);
const Vec2f p2 = pos2 + Vec2f(0.5f, 0.5f);

if (enableAA)
{
    const float aaSize = fringeScale;
    const uint32_t colTrans = col.Value & ~COL32_A_MASK;
    thickness = std::max(thickness, 1.0f);

    const int integerThickness = (int)thickness;
    const float fractionalThickness = thickness - integerThickness;

    const int idxCount = thickLine ? 18 : 12;
    const int vtxCount = thickLine ? 2 * 4 : 2 * 3;
    Reserve(vtxCount, idxCount);

    // Setup temp memory
    std::vector<Vec2f> temp(2 * (!thickLine ? 3 : 5));

    // Layout: [normals | points...]
    Vec2f* temp_normals = temp.data();
    Vec2f* temp_points = temp_normals + 2;

    // Calculate normals (tangents) for each line segment
    float dx = p2.x - p1.x;
    float dy = p2.y - p1.y;
    IM_NORMALIZE2F_OVER_ZERO(dx, dy);
    temp_normals[0].x = dy;
    temp_normals[0].y = -dx;

    temp_normals[1] = temp_normals[0];

    if (!thickLine)
    {
        const float half_draw_size = aaSize;

        // If line is not closed, the first and last points need to be generated differently as there are no normals to blend
        temp_points[0] = p1 + temp_normals[0] * half_draw_size;
        temp_points[1] = p1 - temp_normals[0] * half_draw_size;
        temp_points[2] = p2 + temp_normals[1] * half_draw_size;
        temp_points[3] = p2 - temp_normals[1] * half_draw_size;

        // Average normals
        float dm_x = (temp_normals[0].x + temp_normals[1].x) * 0.5f;
        float dm_y = (temp_normals[0].y + temp_normals[1].y) * 0.5f;
        IM_FIXNORMAL2F(dm_x, dm_y);
        dm_x *= half_draw_size; // dm_x, dm_y are offset to the outer edge of the AA area
        dm_y *= half_draw_size;

        // Add temporary vertices for the outer edges
        Vec2f* out_vtx = &temp_points[2];
        out_vtx[0].x = p2.x + dm_x;
        out_vtx[0].y = p2.y + dm_y;
        out_vtx[1].x = p2.x - dm_x;
        out_vtx[1].y = p2.y - dm_y;

        // Add indicies
        const VertexIndex idx = m_VertexCurrentIndex; // Vertex index for start of line segment
        m_IndexWritePtr[0] = idx + 3;  m_IndexWritePtr[1] = idx;      m_IndexWritePtr[2] = idx + 2; // Right tri 1
        m_IndexWritePtr[3] = idx + 2;  m_IndexWritePtr[4] = idx + 5;  m_IndexWritePtr[5] = idx + 3; // Right tri 2
        m_IndexWritePtr[6] = idx + 4;  m_IndexWritePtr[7] = idx + 1;  m_IndexWritePtr[8] = idx; // Left tri 1
        m_IndexWritePtr[9] = idx;      m_IndexWritePtr[10] = idx + 3; m_IndexWritePtr[11] = idx + 4; // Left tri 2
        m_IndexWritePtr += 12;

        // Add verticies
        m_VertexWritePtr[0].Pos = p1;               m_VertexWritePtr[0].UV = opaqueUv;  m_VertexWritePtr[0].Color = col;       // Center of line
        m_VertexWritePtr[1].Pos = temp_points[0];   m_VertexWritePtr[1].UV = opaqueUv;  m_VertexWritePtr[1].Color = colTrans; // Left-side outer edge
        m_VertexWritePtr[2].Pos = temp_points[1];   m_VertexWritePtr[2].UV = opaqueUv;  m_VertexWritePtr[2].Color = colTrans; // Right-side outer edge
        m_VertexWritePtr[3].Pos = p2;               m_VertexWritePtr[3].UV = opaqueUv;  m_VertexWritePtr[3].Color = col;       // Center of line
        m_VertexWritePtr[4].Pos = temp_points[2];   m_VertexWritePtr[4].UV = opaqueUv;  m_VertexWritePtr[4].Color = colTrans; // Left-side outer edge
        m_VertexWritePtr[5].Pos = temp_points[3];   m_VertexWritePtr[5].UV = opaqueUv;  m_VertexWritePtr[5].Color = colTrans; // Right-side outer edge
        m_VertexWritePtr += 6;
    }
    else
    {
        // [PATH 2] Non texture-based lines (thick): we need to draw the solid line core and thus require four vertices per point
        const float half_inner_thickness = (thickness - aaSize) * 0.5f;

        // If line is not closed, the first and last points need to be generated differently as there are no normals to blend
        temp_points[0] = p1 + temp_normals[0] * (half_inner_thickness + aaSize);
        temp_points[1] = p1 + temp_normals[0] * (half_inner_thickness);
        temp_points[2] = p1 - temp_normals[0] * (half_inner_thickness);
        temp_points[3] = p1 - temp_normals[0] * (half_inner_thickness + aaSize);
        temp_points[4] = p2 + temp_normals[1] * (half_inner_thickness + aaSize);
        temp_points[5] = p2 + temp_normals[1] * (half_inner_thickness);
        temp_points[6] = p2 - temp_normals[1] * (half_inner_thickness);
        temp_points[7] = p2 - temp_normals[1] * (half_inner_thickness + aaSize);

        // Average normals
        float dm_x = (temp_normals[0].x + temp_normals[1].x) * 0.5f;
        float dm_y = (temp_normals[0].y + temp_normals[1].y) * 0.5f;
        IM_FIXNORMAL2F(dm_x, dm_y);
        float dm_out_x = dm_x * (half_inner_thickness + aaSize);
        float dm_out_y = dm_y * (half_inner_thickness + aaSize);
        const float dm_in_x = dm_x * half_inner_thickness;
        const float dm_in_y = dm_y * half_inner_thickness;

        // Add temporary vertices
        Vec2f* out_vtx = &temp_points[4];
        out_vtx[0].x = p2.x + dm_out_x;
        out_vtx[0].y = p2.y + dm_out_y;
        out_vtx[1].x = p2.x + dm_in_x;
        out_vtx[1].y = p2.y + dm_in_y;
        out_vtx[2].x = p2.x - dm_in_x;
        out_vtx[2].y = p2.y - dm_in_y;
        out_vtx[3].x = p2.x - dm_out_x;
        out_vtx[3].y = p2.y - dm_out_y;

        // Add indicies
        const VertexIndex idx = (VertexIndex)m_VertexCurrentIndex; // Vertex index for start of line segment
        m_IndexWritePtr[0] = idx + 5;  m_IndexWritePtr[1] = idx + 1;  m_IndexWritePtr[2] = idx + 2;
        m_IndexWritePtr[3] = idx + 2;  m_IndexWritePtr[4] = idx + 6;  m_IndexWritePtr[5] = idx + 5;
        m_IndexWritePtr[6] = idx + 5;  m_IndexWritePtr[7] = idx + 1;  m_IndexWritePtr[8] = idx + 0;
        m_IndexWritePtr[9] = idx + 0;  m_IndexWritePtr[10] = idx + 4; m_IndexWritePtr[11] = idx + 5;
        m_IndexWritePtr[12] = idx + 6; m_IndexWritePtr[13] = idx + 2; m_IndexWritePtr[14] = idx + 3;
        m_IndexWritePtr[15] = idx + 3; m_IndexWritePtr[16] = idx + 7; m_IndexWritePtr[17] = idx + 6;
        m_IndexWritePtr += 18;

        // Add verticies
        m_VertexWritePtr[0].Pos = temp_points[0]; m_VertexWritePtr[0].UV = opaqueUv; m_VertexWritePtr[0].Color = colTrans;
        m_VertexWritePtr[1].Pos = temp_points[1]; m_VertexWritePtr[1].UV = opaqueUv; m_VertexWritePtr[1].Color = col;
        m_VertexWritePtr[2].Pos = temp_points[2]; m_VertexWritePtr[2].UV = opaqueUv; m_VertexWritePtr[2].Color = col;
        m_VertexWritePtr[3].Pos = temp_points[3]; m_VertexWritePtr[3].UV = opaqueUv; m_VertexWritePtr[3].Color = colTrans;
        m_VertexWritePtr[4].Pos = temp_points[4]; m_VertexWritePtr[4].UV = opaqueUv; m_VertexWritePtr[4].Color = colTrans;
        m_VertexWritePtr[5].Pos = temp_points[5]; m_VertexWritePtr[5].UV = opaqueUv; m_VertexWritePtr[5].Color = col;
        m_VertexWritePtr[6].Pos = temp_points[6]; m_VertexWritePtr[6].UV = opaqueUv; m_VertexWritePtr[6].Color = col;
        m_VertexWritePtr[7].Pos = temp_points[7]; m_VertexWritePtr[7].UV = opaqueUv; m_VertexWritePtr[7].Color = colTrans;
        m_VertexWritePtr += 8;
    }

    m_VertexCurrentIndex += (VertexIndex)vtxCount;
}
else
{
    Reserve(4, 6);

    float dx = p2.x - p1.x;
    float dy = p2.y - p1.y;
    IM_NORMALIZE2F_OVER_ZERO(dx, dy);
    dx *= (thickness * 0.5f);
    dy *= (thickness * 0.5f);

    m_VertexWritePtr[0].Pos.x = p1.x + dy; m_VertexWritePtr[0].Pos.y = p1.y - dx; m_VertexWritePtr[0].UV = opaqueUv; m_VertexWritePtr[0].Color = col;
    m_VertexWritePtr[1].Pos.x = p2.x + dy; m_VertexWritePtr[1].Pos.y = p2.y - dx; m_VertexWritePtr[1].UV = opaqueUv; m_VertexWritePtr[1].Color = col;
    m_VertexWritePtr[2].Pos.x = p2.x - dy; m_VertexWritePtr[2].Pos.y = p2.y + dx; m_VertexWritePtr[2].UV = opaqueUv; m_VertexWritePtr[2].Color = col;
    m_VertexWritePtr[3].Pos.x = p1.x - dy; m_VertexWritePtr[3].Pos.y = p1.y + dx; m_VertexWritePtr[3].UV = opaqueUv; m_VertexWritePtr[3].Color = col;
    m_VertexWritePtr += 4;

    const VertexIndex idx = (VertexIndex)m_VertexCurrentIndex;
    m_IndexWritePtr[0] = idx; m_IndexWritePtr[1] = idx + 1; m_IndexWritePtr[2] = idx + 2;
    m_IndexWritePtr[3] = idx; m_IndexWritePtr[4] = idx + 2; m_IndexWritePtr[5] = idx + 3;
    m_IndexWritePtr += 6;

    m_VertexCurrentIndex += 4;
}
*/