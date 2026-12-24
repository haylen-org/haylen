-- The game of the rollback test: two players who walk and push a ball. It knows nothing of the network and moves by the commands of a step alone, in whole numbers, so the same commands always give the same field.
local Field = {width = 780, height = 560, radius = 28, ball = 20, speed = 5}

-- The buttons of a command, one bit for each direction.
Field.right, Field.left, Field.down, Field.up = 1, 2, 4, 8

function Field.new()
    return {players = {{x = 180, y = 280}, {x = 600, y = 280}}, ball = {x = 390, y = 280, vx = 0, vy = 0}}
end

function Field.direction(buttons)
    return (buttons & 1) - (buttons >> 1 & 1), (buttons >> 2 & 1) - (buttons >> 3 & 1)
end

function Field.clamp(value, size, radius)
    return math.max(radius, math.min(size - radius, value))
end

function Field.step(state, step, buttons)
    local ball = state.ball
    for slot, player in ipairs(state.players) do
        local right, down = Field.direction(buttons[slot])
        player.x = Field.clamp(player.x + right * Field.speed, Field.width, Field.radius)
        player.y = Field.clamp(player.y + down * Field.speed, Field.height, Field.radius)

        local x, y, reach = ball.x - player.x, ball.y - player.y, Field.radius + Field.ball
        if x * x + y * y < reach * reach then
            ball.vx, ball.vy = x // 4, y // 4
        end
    end

    ball.x, ball.vx = Field.roll(ball.x, ball.vx, Field.width, step)
    ball.y, ball.vy = Field.roll(ball.y, ball.vy, Field.height, step)
end

-- Moves the ball along one axis: it bounces off the walls and loses speed every few steps.
function Field.roll(place, speed, size, step)
    local moved = Field.clamp(place + speed, size, Field.ball)
    if moved ~= place + speed then
        speed = -speed
    end
    if step % 6 == 0 and speed ~= 0 then
        speed = speed > 0 and speed - 1 or speed + 1
    end
    return moved, speed
end

return Field
