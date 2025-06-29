using UnityEngine;

public static class MenuNavigatorExtensions
{
    public static Vector2 GetOffset(Vector2 origin, MenuSlideTransition.SlideDirection dir, Vector2 size)
    {
        switch (dir)
        {
            case MenuSlideTransition.SlideDirection.Left: return origin + Vector2.left * size.x;
            case MenuSlideTransition.SlideDirection.Right: return origin + Vector2.right * size.x;
            case MenuSlideTransition.SlideDirection.Up: return origin + Vector2.up * size.y;
            case MenuSlideTransition.SlideDirection.Down: return origin + Vector2.down * size.y;
            default: return origin;
        }
    }
}
