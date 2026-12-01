// Hell und bunt (AdventureMod): hellt die Schatten auf und macht die Farben kraeftiger.
// Textur s0 = fertiges Bild, c0 = (Zeit, 1/Breite, 1/Hoehe, Staerke 0..1).
sampler2D bild : register(s0);
float4 p : register(c0);
float4 main(float2 uv : TEXCOORD0) : COLOR0 {
    float3 c = tex2D(bild, uv).rgb;
    float3 o = c;
    float l = dot(c, float3(0.299, 0.587, 0.114));
    c += 0.16 * (1.0 - smoothstep(0.0, 0.55, l)) * (0.35 + c);    // Schatten anheben, Farbe bleibt
    c = pow(saturate(c), 0.92);                                     // Mitten etwas heller
    l = dot(c, float3(0.299, 0.587, 0.114));
    float s = max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b));
    c = lerp(l.xxx, c, 1.18 + 0.25 * (1.0 - s));                    // bunter, Graues staerker als schon Buntes
    return float4(lerp(o, saturate(c), p.w), 1.0);
}
